/* Minimal freestanding libc for the WebAssembly build: formatting only. */
#ifndef BC_LIBC_STDIO_H
#define BC_LIBC_STDIO_H
#include <stdarg.h>
#include <stddef.h>
int vsnprintf(char *out, size_t size, const char *fmt, va_list ap);
int snprintf(char *out, size_t size, const char *fmt, ...);
#endif
