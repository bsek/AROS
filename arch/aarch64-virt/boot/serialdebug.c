/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: serialdebug.c - PL011 output for the bootstrap. The loader has
          set the UART up, so it is only written to.
*/

#include <inttypes.h>
#include <stdint.h>

#include "serialdebug.h"
#include "io.h"

#define PL011_DR        0x00
#define PL011_FR        0x18
#define PL011_FR_TXFF   (1 << 5)

/* Found by platform_early() */
uintptr_t __uart_base = 0;

void waitSerOUT()
{
    while (rd32le(__uart_base + PL011_FR) & PL011_FR_TXFF)
        ;
}

void putByte(uint8_t chr)
{
    if (!__uart_base)
        return;

    waitSerOUT();
    if (chr == '\n')
    {
        wr32le(__uart_base + PL011_DR, '\r');
        waitSerOUT();
    }
    wr32le(__uart_base + PL011_DR, chr);
}

void serInit(void)
{
}
