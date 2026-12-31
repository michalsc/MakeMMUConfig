/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef SCAN_H
#define SCAN_H

#include <stdint.h>

/* Opens devicetree.resource and mailbox.resource. Returns 0 if this is not Emu68 */
int openResources(void);

/* Collects the areas the 68k can reach but mmu.library does not know of, see regions.h */
void scanAreas(void);

/* The 68040 MMU is allowed (dtoverlay=m68k,mmu) */
int isMMUAllowed(void);

/* Writes a string property as a line of text, nothing if it is missing */
void putProperty(const char *path, const char *name);

/*
    Calls the function for every area where Emu68 can place parts of a Kickstart ROM larger
    than 512K. found is 1 if a resident module of exec lies in the area, so the ROM uses it
*/
void forEachRomArea(void (*function)(uint32_t base, uint32_t size, int found, const char *name));

/* Calls the function for every RAM block of /memory */
void forEachMemory(void (*function)(uint32_t base, uint32_t size));

#endif /* SCAN_H */
