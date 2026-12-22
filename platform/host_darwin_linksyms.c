/*
 * host_darwin_linksyms.c: symbols that the GNU/PE linker scripts
 * (gba_game.ld / gba_game.pe.ld) define, provided as real C definitions on
 * macOS (ld64 has no linker scripts). The value constants match the scripts;
 * the address-used markers are plain arrays (their addresses are the Mach-O
 * layout's, only fed into debug displays and assertions, never the engine).
 */
#include <stdint.h>

/* gba_game.ld: gNumMusicPlayers = 4; gMaxLines = 0; (values) */
#include <stddef.h>

__asm__(".globl _gNumMusicPlayers");
__asm__(".set _gNumMusicPlayers, 4");
__asm__(".globl _gMaxLines");
__asm__(".set _gMaxLines, 0");

/* Test table bounds (crt0.c): no tests linked, so start == stop gives a
 * 0-byte table (crt0 checks span() is a whole number of Test entries).
 * Mach-O has no C-level symbol aliasing, so define __start_tests and then
 * make __stop_tests resolve to the same address through an asm .set/.globl. */
__attribute__((used)) const unsigned char __start_tests[1] = {0};
__asm__(".globl ___stop_tests");
__asm__(".set ___stop_tests, ___start_tests");

/* Empty game bss; crt0 uses these only when gba_game_objects_linked is set,
 * which on macOS is never (weak/NULL under crt0's check). */
__attribute__((used)) const unsigned char game_bss_start[1] = {0};
__attribute__((used)) const unsigned char game_bss_end[1] = {0};
__attribute__((used)) const unsigned char game_bss_objects_end[1] = {0};

/* Address-used end markers. Only debug (debug.c CheckROMSize) and assertion
 * (assertf.c stack_free) paths read them; their actual Mach-O addresses are
 * harmless there. */
__attribute__((used)) const unsigned char __rom_end[1] = {0};
__attribute__((used)) const unsigned char __iwram_end[1] = {0};

/* crt0.c symbols for the reset/soft-reset copies; natively there is no
 * linked EWRAM init, game data or game bss, so all spans are 0. */
__attribute__((used)) const unsigned char gba_linked_ewram_init_start[1] = {0};
__attribute__((used)) const unsigned char gba_linked_ewram_init_end[1] = {0};
__attribute__((used)) const unsigned char game_data_start[1] = {0};
__attribute__((used)) const unsigned char game_data_end[1] = {0};
__attribute__((used)) const unsigned char gba_game_objects_linked[1] = {0};

/* crt0.c's test-runner checks: with a 0-byte table and a positive entry
 * size, crt0_check_test_table validates (0 is a whole number of entries).
 * A define (not weak) satisfies the Mach-O link; the 0-byte table and -1
 * from PlatformTestTableBadEntry mean "no tests to inspect". */
/* A positive entry size: crt0's check (0 bytes % N == 0) passes with a
 * 0-byte table, and the game build has no table to walk. */
const unsigned int gPlatformTestEntrySize = 32;
/* crt0 calls this when the (empty) table check passes; -1 means "no bad
 * entries" (crt0: bad >= 0 is an error, anything else is skipped). */
int PlatformTestTableBadEntry(void) { return -1; }

/* Debug boot trace (src/main.c TRACE_STEP). Prints and flushes so the step
 * is seen even on a crash. */
#include <stdio.h>
#include <stdlib.h>

static int trace_enabled(void)
{
    static int enabled = -1;
    if (enabled < 0)
        enabled = getenv("WISHES_TRACE") != NULL;
    return enabled;
}

void agbmain_trace(int step)
{
    if (trace_enabled())
        fprintf(stderr, "[agbmain step %d]\n", step);
}

void agbmain_hex(unsigned long long value)
{
    if (trace_enabled())
        fprintf(stderr, "[hex %llx]\n", value);
}
