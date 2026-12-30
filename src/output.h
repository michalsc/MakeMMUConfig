/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdint.h>

/* Provided by the platform: writes the text to the output file */
void writeOutput(const char *text, uint32_t length);

void putChar(char c);
/* Returns length of the string */
uint32_t putString(const char *s);
/* Prints the string and fills it with spaces up to given width */
void putPadded(const char *s, uint32_t width);
/* Hexadecimal number with 0x and eight digits */
void putHex(uint32_t value);
void putDec(uint32_t value);
/* Writes what is still in the buffer */
void flushOutput(void);

#endif /* OUTPUT_H */
