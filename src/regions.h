/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef REGIONS_H
#define REGIONS_H

#include <stdint.h>

enum RegionKind {
    REGION_DEVICE,          /* registers: cacheinhibit, marked as IO space */
    REGION_UNCACHED,        /* memory used for DMA: cacheinhibit, not IO space */
    REGION_VIDEO,           /* video memory: cacheinhibit, nonserial, imprecise */
    REGION_SHARED           /* memory the PowerPC and the 68k share: cacheinhibit */
};

struct Region {
    uint32_t base;
    uint32_t size;
    uint8_t  kind;
    char     name[47];
};

/* Adds an area, rounded outwards to 4K pages. An area with the same base, size and kind is added once only */
void addRegion(uint32_t base, uint32_t size, enum RegionKind kind, const char *name, const char *detail);

/* Sorts the areas by base address */
void sortRegions(void);

uint32_t regionCount(void);
const struct Region *getRegion(uint32_t index);

/* Number of areas which did not fit into the list */
uint32_t droppedRegions(void);

#endif /* REGIONS_H */
