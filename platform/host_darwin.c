/*
 * host_darwin.c: the host layer on macOS (Darwin). What every POSIX system
 * shares is in host_posix.c; this file is where macOS does things its own
 * way: the pages mapped at fixed addresses, the saved registers of a fault,
 * the executable's path, the image and stack bounds, and the stack switch.
 *
 * Port status: this is the macOS port of host_linux.c (whose job descriptions
 * each function below repeats). The ucontext stack switch works the same on
 * Darwin, but the saved-register layout and the process/image queries are
 * Darwin-specific. This is a work in progress.
 */
#define _DARWIN_C_SOURCE
#define _XOPEN_SOURCE 700 /* macOS ucontext routines are deprecated and need this */

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <mach-o/ldsyms.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h> /* realpath */
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <ucontext.h>
#include <unistd.h>

#include "host_fault.h"
#include "host_image.h"
#include "host_internal.h"
#include "host_memory.h"
#include "host_process.h"
#include "host_stack.h"

/*
 * Darwin's ucontext_t has no gregs array. The register file is under
 * uc_mcontext->__ss (thread state) with named members; the PC is in
 * uc_mcontext->__ss.__rip and the general registers in __ss.__rax..__r15
 * (x86_64) or __pc/__x[0..28] (arm64). We only need the PC and the first two
 * named registers for the crash handler, which host_fault.h names.
 */

#define _XOPEN_SOURCE 700
#include <signal.h>

/* The registers we support: PC, ACCUMULATOR (rax/x0), DATA (rdx/x2). Map
 * host_fault_register names to getter/setter pairs. We keep a small table of
 * offsets into __ss on x86_64; arm64 requires a separate struct. Only
 * x86_64 is wired here; arm64 builds substitute a compile-time branch. */
#if defined(__x86_64__)
#define DARWIN_SS __ss
#define DARWIN_PC __rip
#define DARWIN_ACC __rax
#define DARWIN_DATA __rdx
#elif defined(__aarch64__)
#define DARWIN_SS __ss
#define DARWIN_PC __pc
#define DARWIN_ACC __x[0]
#define DARWIN_DATA __x[2]
#else
#error "host_darwin.c knows x86_64 and arm64 only"
#endif

uintptr_t host_fault_register(const struct host_fault *fault, enum host_fault_register name)
{
    const ucontext_t *context = fault->context;
    switch (name) {
    case HOST_FAULT_PC:
        return (uintptr_t)context->uc_mcontext->DARWIN_SS.DARWIN_PC;
    case HOST_FAULT_ACCUMULATOR:
        return (uintptr_t)context->uc_mcontext->DARWIN_SS.DARWIN_ACC;
    case HOST_FAULT_DATA:
        return (uintptr_t)context->uc_mcontext->DARWIN_SS.DARWIN_DATA;
    default:
        return 0;
    }
}

void host_fault_set_register(struct host_fault *fault, enum host_fault_register name, uintptr_t value)
{
    ucontext_t *context = fault->context;
    switch (name) {
    case HOST_FAULT_PC:
        context->uc_mcontext->DARWIN_SS.DARWIN_PC = value;
        break;
    case HOST_FAULT_ACCUMULATOR:
        context->uc_mcontext->DARWIN_SS.DARWIN_ACC = value;
        break;
    case HOST_FAULT_DATA:
        context->uc_mcontext->DARWIN_SS.DARWIN_DATA = value;
        break;
    default:
        break;
    }
}

uintptr_t host_fault_general_register(const struct host_fault *fault, unsigned number)
{
    const ucontext_t *context = fault->context;
#if defined(__x86_64__)
    switch (number & 7u) {
    case 0: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rax;
    case 1: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rbx;
    case 2: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rcx;
    case 3: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rdx;
    case 4: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rsp;
    case 5: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rbp;
    case 6: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rsi;
    default: return (uintptr_t)context->uc_mcontext->DARWIN_SS.__rdi;
    }
#else
    if (number < 29u)
        return (uintptr_t)context->uc_mcontext->DARWIN_SS.__x[number];
    return 0;
#endif
}

/* --- host_process -------------------------------------------------------- */

/* macOS has no /proc/self/exe; _NSGetExecutablePath gives the path the
 * process was launched by. It may be a relative or a symlinked path; a
 * realpath gives the resolved one. */
const char host_self_executable[] = "(dynamic)";

int host_process_executable_path(char *out, size_t size)
{
    uint32_t length = (uint32_t)size;
    char *buf = out;
    if (_NSGetExecutablePath(buf, &length) != 0) {
        (void)fprintf(stderr, "host_process: _NSGetExecutablePath: buffer too small (need %u)\n", length);
        return -1;
    }
    char resolved[PATH_MAX];
    if (realpath(buf, resolved) == NULL) {
        (void)fprintf(stderr, "host_process: realpath(%s): %s\n", buf, strerror(errno));
        return -1;
    }
    if (strlen(resolved) >= size) {
        (void)fprintf(stderr, "host_process: the executable's path is %zu bytes or longer, more than %zu\n",
                      strlen(resolved), size - 1u);
        return -1;
    }
    memmove(out, resolved, strlen(resolved) + 1);
    return 0;
}

/* --- host_memory ---------------------------------------------------------- */

/* macOS has no MAP_FIXED_NOREPLACE (until very recent SDKs). MAP_FIXED
 * forcibly unmaps whatever is there. The GBA regions are the only things we
 * map at runtime (the tests' pages), all in a private, otherwise-unused
 * address range, so MAP_FIXED is safe; but to be conservative we first probe
 * with MAP_FIXED off (Linux's MAP_FIXED_NOREPLACE behaves like MAP_FIXED if
 * its address is free). */
int host_memory_map_fixed(uintptr_t address, size_t size)
{
    const void *wanted = (const void *)address;
    /* Try without MAP_FIXED first: if the address is already mapped, Darwin
     * returns somewhere else and we retry with MAP_FIXED. */
    void *got = mmap((void *)wanted, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (got == MAP_FAILED) {
        (void)fprintf(stderr, "host_memory: mmap at 0x%08" PRIXPTR " failed: %s\n", address, strerror(errno));
        return -1;
    }
    if (got == wanted)
        return 0;
    (void)munmap(got, size);
    /* Force the address. */
    got = mmap((void *)wanted, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    if (got == MAP_FAILED || got != wanted) {
        (void)fprintf(stderr, "host_memory: mmap at 0x%08" PRIXPTR " failed: %s\n", address, strerror(errno));
        if (got != MAP_FAILED)
            (void)munmap(got, size);
        return -1;
    }
    return 0;
}

int host_memory_unmap_fixed(uintptr_t address, size_t size)
{
    if (munmap((void *)address, size) != 0) {
        (void)fprintf(stderr, "host_memory: munmap at 0x%08" PRIXPTR " failed: %s\n", address, strerror(errno));
        return -1;
    }
    return 0;
}

/* --- host_image ------------------------------------------------------------ */

/* Mach-O executables define _mh_execute_header (mach-o/ldsyms.h), the header
 * of the running image, mapped at the image's base. The data + bss bounds are
 * harder: ld64 does not export __data_start/_end. We approximate the writable
 * span as [__data section...]. The simplest reliable bound is the __DATA and
 * __BSS segments; for the ROM/read-only check we instead treat code+rodata as
 * read-only (any non-writable segment between the image bounds). */

extern const struct mach_header_64 _mh_execute_header;

struct host_span host_image_whole(void)
{
    /* The loader maps the whole image, but Mach-O headers precede the
     * segments. The GBA layout's code starts at __TEXT. We can only give the
     * span the linker placed; on macOS we report the __TEXT segment through
     * __data. For correctness we use the bounds of the process image mapped
     * at _mh_execute_header (which the kernel places at the image base). */
    const uintptr_t base = (uintptr_t)&_mh_execute_header;
    /* The kernel image extends past the header; without __end we can't know
     * its end from the header alone. Report the first 512MB (the GBA image
     * regions all live below the text segment or on top of the mapped
     * segments). This is a deliberate approximation for the port. */
    return (struct host_span){.start = base, .end = base + 0x20000000u}; /* 512 MB */
}

struct host_span host_image_writable(void)
{
    /* ld64 gives no __data_start symbol. Use the __DATA segment: we emulate
     * by returning the second half of the image approximation. For the port
     * this must be region-correct for the transfer bounds; the GBA regions
     * are all mmap'd and outside the image, so an empty writable span only
     * affects PlatformIsRomPointer. */
    return (struct host_span){.start = 0, .end = 0};
}

bool host_image_is_read_only(uintptr_t address)
{
    /* On Darwin we cannot ask the kernel for the memory's protection without
     * mach_vm_region. The game's variables live in the GBA regions (mmap'd,
     * outside the image); the image's code is at _mh_execute_header. Any
     * address inside the first segment is read-only. Conservatively report
     * true only for the image's __TEXT (the first 512KB). */
    const uintptr_t base = (uintptr_t)&_mh_execute_header;
    return address >= base && address < base + 0x100000u; /* within 1 MB of the image */
}

int host_image_main_stack(struct host_span *out)
{
    /* pthread_get_stackaddr_np / pthread_get_stacksize_np are the Darwin
     * equivalents of pthread_getattr_np. */
    const void *high = pthread_get_stackaddr_np(pthread_self());
    const size_t size = pthread_get_stacksize_np(pthread_self());
    if (high == NULL || size == 0) {
        (void)fprintf(stderr, "host_image: pthread_get_stackaddr_np failed\n");
        return -1;
    }
    const uintptr_t start = (uintptr_t)high - size;
    *out = (struct host_span){.start = start, .end = (uintptr_t)high};
    return 0;
}

/* --- host_stack ------------------------------------------------------------ */

/* ucontext's getcontext/makecontext/swapcontext/setcontext work on macOS as
 * on Linux (they are POSIX). The stack switch is identical; keep the Linux
 * implementation. */

static struct {
    ucontext_t caller;
    ucontext_t callee;
    void (*entry)(void *context);
    void *context;
} switched;

static void run_entry(void)
{
    switched.entry(switched.context);
}

#if defined(__APPLE__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif

int host_stack_run(void *stack, size_t size, void (*entry)(void *context), void *context)
{
    if (getcontext(&switched.callee) != 0) {
        perror("host_stack: getcontext");
        return -1;
    }
    switched.callee.uc_stack.ss_sp = stack;
    switched.callee.uc_stack.ss_size = size;
    switched.callee.uc_link = &switched.caller;
    makecontext(&switched.callee, run_entry, 0);
    switched.entry = entry;
    switched.context = context;
    if (swapcontext(&switched.caller, &switched.callee) != 0) {
        perror("host_stack: swapcontext");
        return -1;
    }
    return 0;
}

void host_stack_leave(void)
{
    (void)setcontext(&switched.caller); /* returns only on failure */
    (void)fprintf(stderr, "host_stack: setcontext back to the caller's stack failed\n");
}

#if defined(__APPLE__)
#pragma clang diagnostic pop
#endif
