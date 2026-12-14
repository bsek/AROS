/*
    Copyright (C) 2013-2026, The AROS Development Team. All rights reserved.
*/

#include <stdarg.h>
#include <stdint.h>

#include "serialdebug.h"

void putBytes(const char *str)
{
    while(*str)
    {
        putByte(*str++);
    }
}

/*
 * The bootstrap is position independent, so it cannot link the C library
 * (built for the large code model). This covers the formats it uses:
 * %c %s %d %u %x %p with an optional '0' flag, width and 'l'.
 */
static void kputnum(uint64_t val, int base, int width, char pad, int neg)
{
    char buf[24];
    int n = 0;

    do
    {
        buf[n++] = "0123456789abcdef"[val % base];
        val /= base;
    } while (val);

    if (neg && pad == '0')
    {
        putByte('-');
        width--;
    }
    else if (neg)
        buf[n++] = '-';

    while (width-- > n)
        putByte(pad);
    while (n)
        putByte(buf[--n]);
}

void kprintf(const char *format, ...)
{
    va_list vp;

    va_start(vp, format);
    while (*format)
    {
        char pad = ' ';
        int width = 0, lng = 0;
        int64_t sval;

        if (*format != '%')
        {
            putByte(*format++);
            continue;
        }
        format++;
        if (*format == '0')
            pad = '0';
        while (*format >= '0' && *format <= '9')
            width = width * 10 + (*format++ - '0');
        while (*format == 'l')
        {
            lng = 1;
            format++;
        }

        switch (*format)
        {
        case 'c':
            putByte((char)va_arg(vp, int));
            break;
        case 's':
            putBytes(va_arg(vp, const char *));
            break;
        case 'd':
            sval = lng ? va_arg(vp, int64_t) : va_arg(vp, int);
            kputnum(sval < 0 ? -sval : sval, 10, width, pad, sval < 0);
            break;
        case 'u':
            kputnum(lng ? va_arg(vp, uint64_t) : va_arg(vp, unsigned int), 10, width, pad, 0);
            break;
        case 'x':
            kputnum(lng ? va_arg(vp, uint64_t) : va_arg(vp, unsigned int), 16, width, pad, 0);
            break;
        case 'p':
            kputnum((uintptr_t)va_arg(vp, void *), 16, 16, '0', 0);
            break;
        case '\0':
            format--;
            break;
        default:
            putByte(*format);
            break;
        }
        format++;
    }
    va_end(vp);
}
