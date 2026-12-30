/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include <exec/types.h>

#include <proto/exec.h>

#include "config.h"
#include "output.h"
#include "regions.h"
#include "scan.h"

static const char *cacheMode(uint8_t kind)
{
    switch (kind)
    {
        case REGION_DEVICE:
            return "valid cacheinhibit io";
        case REGION_UNCACHED:
            return "valid cacheinhibit noio";
        default:
            return "valid writethrough noio";
    }
}

static void putMemory(uint32_t base, uint32_t size)
{
    putString(";   ");
    putHex(base);
    putChar('-');
    putHex(base + size - 1);
    putString(" (");
    putDec(size >> 20);
    putString(" MB)\n");
}

static int overlaps(const struct Region *a, const struct Region *b)
{
    return a->base <= b->base + b->size - 1 && b->base <= a->base + a->size - 1;
}

static void putRegion(uint32_t index)
{
    const struct Region *region = getRegion(index);

    putString("SetCacheMode    from ");
    putHex(region->base);
    putString(" size ");
    putHex(region->size);
    putChar(' ');
    putPadded(cacheMode(region->kind), 24);
    putString(" ; ");
    putString(region->name);
    putChar('\n');

    for (uint32_t i = 0; i < index; i++)
    {
        if (overlaps(region, getRegion(i)))
        {
            putString("; WARNING: overlaps the line for ");
            putString(getRegion(i)->name);
            putChar('\n');
        }
    }

    if (TypeOfMem((APTR)region->base) != 0)
        putString("; WARNING: this area is in the exec memory list\n");
}

void writeConfig(const char *version, int section_only)
{
    if (!section_only)
    {
        putString(";*************************************************************************\n"
                  ";** MMU Configuration file for Emu68                                    **\n"
                  ";**                                                                     **\n"
                  ";** read on startup by the mmu.library. This template was written by    **\n"
                  ";** MakeMMUConfig from the device tree of this machine. Check it, then  **\n"
                  ";** copy it to ENVARC:MMU-Configuration.                                **\n"
                  ";*************************************************************************\n\n"
                  "ClearTTx        ;ignore all TTx registers\n\n");
    }

    putString(SECTION_START ", written by ");
    putString(version);
    putString(" ---\n"
              "; MakeMMUConfig UPDATE replaces everything up to the end line of this\n"
              "; section. Put lines of your own after it.\n"
              "; Emu68: ");
    putProperty("/emu68", "idstring");
    putString("\n; Machine: ");
    putProperty("/", "model");
    putString("\n; Emu68 ignores the cache modes of pages for now. They are given as they\n"
              "; fit the memory, and the IO flag keeps MuForce from reading registers.\n\n");

    if (!isMMUAllowed())
    {
        putString("; WARNING: the 68040 MMU is not allowed in this Emu68 setup. Add\n"
                  ";          dtoverlay=m68k,mmu to config.txt, or mmu.library will find\n"
                  ";          no MMU.\n\n");
    }

    putString("; RAM of the 68k from /memory. devicetree.resource adds it to exec and\n"
              "; mmu.library maps it from the exec memory list, nothing to do here:\n");
    forEachMemory(putMemory);
    putChar('\n');

    for (uint32_t i = 0; i < regionCount(); i++)
        putRegion(i);

    if (droppedRegions())
    {
        putString("; WARNING: ");
        putDec(droppedRegions());
        putString(" more areas were found but not written\n");
    }

    putString("\n; ROM board of Emu68 (virtual Zorro III, manufacturer 28019, product 2):\n"
              "; its ROM, the modules and the device tree, mapped read only\n"
              "For 28019 2 SetCacheMode {base} {size} writethrough rom\n");

    putString("\n; Not in the device tree, add by hand if a driver of yours needs it:\n"
              "; - small fixed mappings of Emu68 outside the windows above (Pi 5:\n"
              ";   timer, SDHCI, GIO_AON, V3D, fan controller and others)\n"
              "; - buffers Emu68 maps after boot (Pi 5 display buffer)\n"
              "; Use:  SetCacheMode from <base> size <size> valid cacheinhibit io\n"
              SECTION_END "\n");

    flushOutput();
}
