#ifndef WISHES_TRACE_H
#define WISHES_TRACE_H
void wishes_trace_start(const char *directory, const char *build);
void wishes_trace(const char *fmt, ...) __attribute__((format(printf,1,2)));
void wishes_trace_frame(void);
#endif
