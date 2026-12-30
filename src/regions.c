/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "regions.h"

#define MAX_REGIONS 64

static struct Region regions[MAX_REGIONS];
/* Sorting moves indexes only: without libc there is no memcpy for structure copies */
static uint8_t order[MAX_REGIONS];
static uint32_t count;
static uint32_t dropped;

static void copyName(char *dst, const char *a, const char *b)
{
    uint32_t i = 0;

    while (a && *a && i < sizeof(regions[0].name) - 1)
        dst[i++] = *a++;
    while (b && *b && i < sizeof(regions[0].name) - 1)
        dst[i++] = *b++;

    dst[i] = 0;
}

void addRegion(uint32_t base, uint32_t size, enum RegionKind kind, const char *name, const char *detail)
{
    uint32_t end;

    if (size == 0)
        return;

    /* mmu.library works on pages, round outwards to 4K */
    end = base + size - 1;
    if (end < base)
        end = 0xffffffff;
    base &= ~0xfffUL;
    end |= 0xfff;
    size = end - base + 1;

    /* The same window can be published twice (Pi 5: /soc ranges and /emu68/bcm2712-mmio) */
    for (uint32_t i = 0; i < count; i++)
    {
        if (regions[i].base == base && regions[i].size == size && regions[i].kind == kind)
            return;
    }

    if (count == MAX_REGIONS)
    {
        dropped++;
        return;
    }

    regions[count].base = base;
    regions[count].size = size;
    regions[count].kind = kind;
    copyName(regions[count].name, name, detail);
    order[count] = count;
    count++;
}

void sortRegions(void)
{
    for (uint32_t i = 1; i < count; i++)
    {
        uint8_t index = order[i];
        uint32_t j;

        for (j = i; j > 0 && regions[order[j - 1]].base > regions[index].base; j--)
            order[j] = order[j - 1];

        order[j] = index;
    }
}

uint32_t regionCount(void)
{
    return count;
}

const struct Region *getRegion(uint32_t index)
{
    return &regions[order[index]];
}

uint32_t droppedRegions(void)
{
    return dropped;
}
