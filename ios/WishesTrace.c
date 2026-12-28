// Write each breadcrumb directly to the file descriptor. No crash handler:
// iOS keeps its own exception registers and stack, including watchdog kills.
#include "WishesTrace.h"
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <pthread.h>
#include <stdarg.h>
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int directoryFD = -1, logFD = -1;
static size_t written;
static unsigned long long start;
static unsigned sequence;
static char version[32];
static unsigned long long clockMS(void) {
    struct timespec ts = {0};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec*1000 + ts.tv_nsec/1000000;
}
static void rotate(void) {
    if (logFD >= 0) close(logFD);
    logFD = -1;
    const char *files[] = {"current.log","previous.log","older.log","oldest.log"};
    for (int i=3; i>0; --i)
        if (renameat(directoryFD,files[i-1],directoryFD,files[i]) && errno!=ENOENT)
            return; // Never truncate an old session if archiving failed.
    logFD = openat(directoryFD,files[0],O_CREAT|O_EXCL|O_WRONLY|O_APPEND|O_CLOEXEC|O_NOFOLLOW,0600);
    written = 0;
}
void wishes_trace_start(const char *path, const char *build) {
    if (mkdir(path,0700) && errno!=EEXIST) return;
    directoryFD = open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(directoryFD<0) return;
    start = clockMS();
    snprintf(version,sizeof(version),"%s",build);
    rotate();
    wishes_trace("session begin");
}
void wishes_trace(const char *fmt, ...) {
    int saved = errno;
    pthread_mutex_lock(&lock);
    if (logFD >= 0) {
        char line[768];
        int n = snprintf(line,sizeof(line),"%lld +%llums b%s pid=%ld #%u ",
            (long long)time(NULL),clockMS()-start,version,(long)getpid(),++sequence);
        if (n>0 && (size_t)n < sizeof(line)-2) {
            va_list ap;
            va_start(ap,fmt);
            vsnprintf(line+n,sizeof(line)-n-1,fmt,ap);
            va_end(ap);
            size_t size=strlen(line);
            line[size++]='\n';
            if (written+size>256*1024) rotate();
            for(size_t off=0; logFD>=0 && off<size;) {
                ssize_t count=write(logFD,line+off,size-off);
                if(count<0 && errno==EINTR) continue;
                if(count<=0){close(logFD);logFD=-1;break;}
                written+=(size_t)count;
                off+=(size_t)count;
            }
        }
    }
    pthread_mutex_unlock(&lock);
    errno = saved;
}
