/* Minimal freestanding libc for the WebAssembly build. */
#ifndef BC_LIBC_STRING_H
#define BC_LIBC_STRING_H
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char *strncpy(char *d, const char *s, size_t n);
char *strcpy(char *d, const char *s);
#endif
