/*
 * lib.c — Standard library stubs for nostdlib bare-metal environment.
 * Provides memset() and memcpy() required by FreeRTOS kernel.
 */

#include <stddef.h>

void *memset(void *s, int c, size_t n)
{
    unsigned char *p = (unsigned char *)s;

    while (n-- > 0)
    {
        *p++ = (unsigned char)c;
    }
    return s;
}

void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char       *d = (unsigned char *)dest;
    const unsigned char *s = (const unsigned char *)src;

    while (n-- > 0)
    {
        *d++ = *s++;
    }
    return dest;
}
