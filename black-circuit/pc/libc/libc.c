/* Minimal freestanding libc and libm for the WebAssembly build of Black Circuit. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "include/math.h"
#include "include/stdio.h"
#include "include/string.h"

/* ------------------------------------------------------------------ string */
void *memset(void *d, int c, size_t n) {
    unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}
void *memcpy(void *d, const void *s, size_t n) {
    unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) *p++ = *q++;
    return d;
}
void *memmove(void *d, const void *s, size_t n) {
    unsigned char *p = d;
    const unsigned char *q = s;
    if (p < q) while (n--) *p++ = *q++;
    else { p += n; q += n; while (n--) *--p = *--q; }
    return d;
}
int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *p = a, *q = b;
    for (; n; n--, p++, q++)
        if (*p != *q) return *p - *q;
    return 0;
}
size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}
char *strncpy(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
char *strcpy(char *d, const char *s) {
    char *r = d;
    while ((*d++ = *s++)) {}
    return r;
}

/* ------------------------------------------------------------------ formatting */
/* Supports %d %i %u %x %c %s %% with the '-' and '0' flags and a width. */
int vsnprintf(char *out, size_t size, const char *fmt, va_list ap) {
    size_t n = 0;
#define PUT(ch) do { if (n + 1 < size) out[n] = (ch); n++; } while (0)
    for (; *fmt; fmt++) {
        char buf[24];
        const char *text = buf;
        int left = 0, zero = 0, width = 0, len = 0, i;
        if (*fmt != '%') { PUT(*fmt); continue; }
        fmt++;
        for (;; fmt++) {
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else break;
        }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        while (*fmt == 'l' || *fmt == 'h' || *fmt == 'z') fmt++;
        switch (*fmt) {
        case 'd': case 'i': case 'u': case 'x': {
            unsigned long v;
            int neg = 0, base = *fmt == 'x' ? 16 : 10, k = 0;
            char digits[24];
            if (*fmt == 'u' || *fmt == 'x') v = va_arg(ap, unsigned);
            else {
                int s = va_arg(ap, int);
                neg = s < 0;
                v = neg ? 0ul - (unsigned long)(long)s : (unsigned long)s;
            }
            do { digits[k++] = "0123456789abcdef"[v % (unsigned)base]; v /= (unsigned)base; } while (v);
            if (neg && !zero) buf[len++] = '-';
            if (neg && zero) { PUT('-'); width--; }
            while (k) buf[len++] = digits[--k];
            break;
        }
        case 'c': buf[len++] = (char)va_arg(ap, int); break;
        case 's': text = va_arg(ap, const char *); if (!text) text = "(null)"; len = (int)strlen(text); break;
        case '%': buf[len++] = '%'; break;
        case 0: fmt--; break;
        default: buf[len++] = *fmt; break;
        }
        if (!left) for (i = len; i < width; i++) PUT(zero && text == buf ? '0' : ' ');
        for (i = 0; i < len; i++) PUT(text[i]);
        if (left) for (i = len; i < width; i++) PUT(' ');
    }
    if (size) out[n < size ? n : size - 1] = 0;
#undef PUT
    return (int)n;
}

int snprintf(char *out, size_t size, const char *fmt, ...) {
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(out, size, fmt, ap);
    va_end(ap);
    return n;
}

/* ------------------------------------------------------------------ math (single precision is plenty here) */
static const double PI = 3.14159265358979323846;

static double sin_poly(double x) { /* |x| <= pi/4 */
    double x2 = x * x;
    return x * (1 + x2 * (-1.0 / 6 + x2 * (1.0 / 120 + x2 * (-1.0 / 5040 + x2 * (1.0 / 362880)))));
}
static double cos_poly(double x) {
    double x2 = x * x;
    return 1 + x2 * (-0.5 + x2 * (1.0 / 24 + x2 * (-1.0 / 720 + x2 * (1.0 / 40320 + x2 * (-1.0 / 3628800)))));
}
static double sincos(double x, int cosine) {
    double q = __builtin_floor(x / (PI / 2) + 0.5), r = x - q * (PI / 2);
    int k = ((int)(long long)q + (cosine ? 1 : 0)) & 3;
    switch (k) {
    case 0: return sin_poly(r);
    case 1: return cos_poly(r);
    case 2: return -sin_poly(r);
    default: return -cos_poly(r);
    }
}
float sinf(float x) { return (float)sincos(x, 0); }
float cosf(float x) { return (float)sincos(x, 1); }
float tanf(float x) { return (float)(sincos(x, 0) / sincos(x, 1)); }

float atanf(float xf) {
    double x = xf, sign = 1, r, x2;
    int invert = 0;
    if (x < 0) { x = -x; sign = -1; }
    if (x > 1) { x = 1 / x; invert = 1; }
    /* atan(x) = 2 atan(x / (1 + sqrt(1 + x^2))) brings |x| <= 0.42 */
    x = x / (1 + __builtin_sqrt(1 + x * x));
    x2 = x * x;
    r = x * (1 + x2 * (-1.0 / 3 + x2 * (1.0 / 5 + x2 * (-1.0 / 7 + x2 * (1.0 / 9 + x2 * (-1.0 / 11 + x2 * (1.0 / 13)))))));
    r *= 2;
    if (invert) r = PI / 2 - r;
    return (float)(sign * r);
}
float atan2f(float y, float x) {
    if (x > 0) return atanf(y / x);
    if (x < 0) return y >= 0 ? atanf(y / x) + (float)PI : atanf(y / x) - (float)PI;
    return y > 0 ? (float)(PI / 2) : y < 0 ? (float)(-PI / 2) : 0;
}
float expf(float xf) {
    double x = xf, r = 1, t = 1;
    int k = (int)__builtin_floor(x / 0.69314718055994530942 + 0.5), i;
    x -= k * 0.69314718055994530942;
    for (i = 1; i < 14; i++) { t *= x / i; r += t; }
    while (k > 0) { r *= 2; k--; }
    while (k < 0) { r *= 0.5; k++; }
    return (float)r;
}
float logf(float xf) {
    double x = xf, y, y2, r = 0;
    int e = 0, i;
    if (x <= 0) return -1e30f;
    while (x > 2) { x *= 0.5; e++; }
    while (x < 1) { x *= 2; e--; }
    y = (x - 1) / (x + 1);
    y2 = y * y;
    for (i = 15; i >= 1; i -= 2) r = r * y2 + 1.0 / i;
    return (float)(2 * y * r + e * 0.69314718055994530942);
}
float powf(float x, float y) {
    if (y == 0) return 1;
    if (x <= 0) return 0;
    return expf(y * logf(x));
}
