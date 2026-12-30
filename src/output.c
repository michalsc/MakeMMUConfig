/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "output.h"

static char buffer[256];
static uint32_t position;

void flushOutput(void)
{
    if (position)
    {
        writeOutput(buffer, position);
        position = 0;
    }
}

void putChar(char c)
{
    buffer[position++] = c;

    if (c == '\n' || position == sizeof(buffer))
        flushOutput();
}

uint32_t putString(const char *s)
{
    uint32_t length = 0;

    while (*s)
    {
        putChar(*s++);
        length++;
    }

    return length;
}

void putPadded(const char *s, uint32_t width)
{
    uint32_t length = putString(s);

    while (length++ < width)
        putChar(' ');
}

void putHex(uint32_t value)
{
    putString("0x");

    for (int shift = 28; shift >= 0; shift -= 4)
        putChar("0123456789abcdef"[(value >> shift) & 15]);
}

void putDec(uint32_t value)
{
    char digits[10];
    int count = 0;

    do
    {
        digits[count++] = '0' + value % 10;
        value /= 10;
    } while (value);

    while (count)
        putChar(digits[--count]);
}
