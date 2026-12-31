/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/resident.h>

#include <proto/exec.h>
#include <proto/devicetree.h>
#include <proto/mailbox.h>

#include "output.h"
#include "regions.h"
#include "scan.h"

/* Lowest address of the window in which Emu68 maps peripherals for the 68k (AS_BASE in address_space.h) */
#define WINDOW_BASE     0x80000000

/*
    Boot stack of the PowerPC (64K below 0xfff00000) and its ROM above it. The 68k uses the
    stack for the first handshake with the PowerPC, see PPC_ExecutionLoop.cpp of Emu68
*/
#define PPC_SHARED_BASE     0xffef0000
#define PPC_SHARED_SIZE     0x00100000

/* Mailbox property tag: base and size of the VideoCore memory */
#define TAG_GET_VC_MEMORY   0x00010006

extern struct ExecBase *SysBase;
APTR DeviceTreeBase;
APTR MailboxBase;

/* Property value as an array of cells, and its length in cells */
static const ULONG *getCells(APTR key, const char *name, ULONG *count)
{
    APTR property = DT_FindProperty(key, (CONST_STRPTR)name);

    if (property == NULL)
    {
        *count = 0;
        return NULL;
    }

    *count = DT_GetPropLen(property) / 4;
    return DT_GetPropValue(property);
}

/* #address-cells or #size-cells of the node itself */
static ULONG getLocalCells(APTR key, const char *name, ULONG default_value)
{
    ULONG count;
    const ULONG *value = getCells(key, name, &count);

    return (value && count) ? value[0] : default_value;
}

/* The same, searched in the parents too. DT_FindPropertyRecursive is not used, it needs resource 1.5 */
static ULONG getInheritedCells(APTR key, const char *name, ULONG default_value)
{
    while (key)
    {
        ULONG count;
        const ULONG *value = getCells(key, name, &count);

        if (value && count)
            return value[0];

        key = DT_GetParent(key);
    }

    return default_value;
}

static int startsWith(const char *s, const char *prefix)
{
    while (*prefix)
    {
        if (*s++ != *prefix++)
            return 0;
    }

    return 1;
}

/* Child of the root named prefix or prefix@unit */
static APTR findRootChild(const char *prefix)
{
    APTR root = DT_OpenKey((CONST_STRPTR)"/");
    APTR child = NULL;

    while ((child = DT_GetChild(root, child)))
    {
        const char *name = (const char *)DT_GetKeyName(child);

        if (startsWith(name, prefix))
        {
            const char *rest = name;

            for (const char *p = prefix; *p; p++)
                rest++;

            if (*rest == 0 || *rest == '@')
                return child;
        }
    }

    return NULL;
}

/*
    "ranges" of a bus node, as Emu68 left it: the CPU address of each range mapped for the 68k
    was replaced by a 32-bit address in its window, with the upper cells cleared. Ranges which
    could not be mapped keep their original address, so only those in the window are taken.
    Emu68 skips ranges of /scb mapping an address onto itself, and so does this function.
*/
static void addBusRanges(APTR key, int skip_identity)
{
    ULONG count;
    const ULONG *ranges;
    ULONG bus_cells, cpu_cells, size_cells, entry;
    const char *name;

    if (key == NULL || (ranges = getCells(key, "ranges", &count)) == NULL)
        return;

    name = (const char *)DT_GetKeyName(key);
    bus_cells = getInheritedCells(key, "#address-cells", 1);
    cpu_cells = getLocalCells(DT_GetParent(key), "#address-cells", 1);
    size_cells = getInheritedCells(key, "#size-cells", 1);
    entry = bus_cells + cpu_cells + size_cells;

    if (bus_cells == 0 || bus_cells > 3 || cpu_cells == 0 || cpu_cells > 2 || size_cells == 0 || size_cells > 2)
        return;

    for (ULONG pos = 0; pos + entry <= count; pos += entry)
    {
        const ULONG *bus = &ranges[pos];
        const ULONG *cpu = &ranges[pos + bus_cells];
        const ULONG *size = &ranges[pos + bus_cells + cpu_cells];
        ULONG address = cpu[cpu_cells - 1];

        if (cpu_cells == 2 && cpu[0] != 0)
            continue;
        if (size_cells == 2 && size[0] != 0)
            continue;
        if (address < WINDOW_BASE)
            continue;
        if (skip_identity && bus[bus_cells - 1] == address && (bus_cells < 2 || bus[bus_cells - 2] == 0))
            continue;

        addRegion(address, size[size_cells - 1], REGION_DEVICE, "/", name);
    }
}

/* MMIO window of the PCIe controller, published by Emu68 as emu68,pci-mmio-virt and -size */
static void addPCIeWindow(void)
{
    APTR property = DT_FindProperty(DT_OpenKey((CONST_STRPTR)"/aliases"), (CONST_STRPTR)"pcie0");
    const char *path;
    const ULONG *virt, *size;
    ULONG count;
    APTR pcie;

    if (property == NULL)
        return;

    path = DT_GetPropValue(property);
    if ((pcie = DT_OpenKey((CONST_STRPTR)path)) == NULL)
        return;

    virt = getCells(pcie, "emu68,pci-mmio-virt", &count);
    if (virt == NULL)
        return;

    size = getCells(pcie, "emu68,pci-mmio-size", &count);
    if (size == NULL)
        return;

    addRegion(virt[0], size[0], REGION_DEVICE, "PCIe window ", path);
}

/* Property with <base size> */
static void addPair(APTR key, const char *property, enum RegionKind kind, const char *name)
{
    ULONG count;
    const ULONG *value = getCells(key, property, &count);

    if (value && count >= 2)
        addRegion(value[0], value[1], kind, name, NULL);
}

static void addEmu68Nodes(APTR emu68)
{
    APTR child = NULL;

    addPair(emu68, "vc4-mem", REGION_VIDEO, "RTG frame buffer (vc4-mem)");
    addPair(emu68, "unicam-mem", REGION_UNCACHED, "camera buffer (unicam-mem)");

    while ((child = DT_GetChild(emu68, child)))
    {
        const char *name = (const char *)DT_GetKeyName(child);

        if (startsWith(name, "cma"))
        {
            addPair(child, "reg", REGION_UNCACHED, "CMA (cma.resource)");
        }
        else if (startsWith(name, "bcm2712-mmio"))
        {
            /* Pi 5: windows to the 40-bit address space, each <phys_hi phys_lo m68k_address size> */
            APTR property = NULL;

            while ((property = DT_GetProperty(child, property)))
            {
                const ULONG *value = DT_GetPropValue(property);

                if (DT_GetPropLen(property) == 16)
                    addRegion(value[2], value[3], REGION_DEVICE, "BCM2712 window ",
                              (const char *)DT_GetPropName(property));
            }
        }
        else if (startsWith(name, "bcm2712-pcie1"))
        {
            addPair(child, "bar-virt", REGION_DEVICE, "BCM2712 PCIe1 window");
        }
    }
}

/* Memory of the VideoCore, Emu68 maps it for the 68k on the Pi 3 and Pi 4 */
static void addVideoCoreMemory(void)
{
    static ULONG command[8];

    if (MailboxBase == NULL)
        return;

    command[0] = sizeof(command);
    command[1] = 0;
    command[2] = TAG_GET_VC_MEMORY;
    command[3] = 8;
    command[4] = 0;
    command[5] = 0;
    command[6] = 0;
    command[7] = 0;

    MB_RawCommand(command);

    if (command[0] != 0xffffffff && command[6] != 0)
        addRegion(command[5], command[6], REGION_VIDEO, "VideoCore memory", NULL);
}

int openResources(void)
{
    DeviceTreeBase = OpenResource((CONST_STRPTR)"devicetree.resource");
    MailboxBase = OpenResource((CONST_STRPTR)"mailbox.resource");

    return DeviceTreeBase != NULL && DT_OpenKey((CONST_STRPTR)"/emu68") != NULL;
}

void scanAreas(void)
{
    /* Memory outside of the exec memory list first, peripherals after it */
    addEmu68Nodes(DT_OpenKey((CONST_STRPTR)"/emu68"));

    /* The Pi 5 path of Emu68 does not map the VideoCore memory */
    if (DT_OpenKey((CONST_STRPTR)"/emu68/bcm2712-mmio") == NULL)
        addVideoCoreMemory();

    addBusRanges(findRootChild("soc"), 0);
    addBusRanges(findRootChild("scb"), 1);
    addPCIeWindow();

    if (DT_FindProperty(DT_OpenKey((CONST_STRPTR)"/emu68"), (CONST_STRPTR)"enable-ppc"))
        addRegion(PPC_SHARED_BASE, PPC_SHARED_SIZE, REGION_SHARED, "shared by the PowerPC and the 68k", NULL);

    sortRegions();
}

int isMMUAllowed(void)
{
    return DT_FindProperty(DT_OpenKey((CONST_STRPTR)"/emu68"), (CONST_STRPTR)"enable-m68k-mmu") != NULL;
}

void putProperty(const char *path, const char *name)
{
    APTR property = DT_FindProperty(DT_OpenKey((CONST_STRPTR)path), (CONST_STRPTR)name);

    if (property)
    {
        const char *value = DT_GetPropValue(property);
        ULONG length = DT_GetPropLen(property);

        while (length-- && *value)
        {
            if (*value >= ' ')
                putChar(*value);
            value++;
        }
    }
}

/*
    Places of a ROM larger than 512K, as Emu68 maps them (start.c). Their contents are not read:
    0xa00000-0xbfffff are mirrors of the CIAs on some machines, and reading a CIA has side effects.
    The resident modules exec has found tell instead which of them the ROM uses.
*/
static const struct {
    uint32_t base;
    uint32_t size;
    const char *name;
} rom_areas[] = {
    { 0x00a80000, 0x00100000, "ROM above 1MB (2MB ROMs)" },
    { 0x00e00000, 0x00080000, "extended ROM (1MB and 2MB ROMs)" },
    { 0x00f00000, 0x00080000, "copy of the extended ROM (1MB ROMs)" },
};

static int hasResident(uint32_t base, uint32_t size)
{
    APTR *list = (APTR *)SysBase->ResModules;

    while (list && *list)
    {
        uint32_t address = (uint32_t)*list;

        /* An entry with the highest bit set links to the next table */
        if (address & 0x80000000)
        {
            list = (APTR *)(address & 0x7fffffff);
            continue;
        }

        if (address >= base && address - base < size)
            return 1;

        list++;
    }

    return 0;
}

void forEachRomArea(void (*function)(uint32_t base, uint32_t size, int found, const char *name))
{
    for (uint32_t i = 0; i < sizeof(rom_areas) / sizeof(rom_areas[0]); i++)
        function(rom_areas[i].base, rom_areas[i].size, hasResident(rom_areas[i].base, rom_areas[i].size),
                 rom_areas[i].name);
}

void forEachMemory(void (*function)(uint32_t base, uint32_t size))
{
    APTR root = DT_OpenKey((CONST_STRPTR)"/");
    ULONG address_cells = getLocalCells(root, "#address-cells", 1);
    ULONG size_cells = getLocalCells(root, "#size-cells", 1);
    ULONG entry = address_cells + size_cells;
    ULONG count;
    const ULONG *reg = getCells(findRootChild("memory"), "reg", &count);

    if (reg == NULL || address_cells == 0 || address_cells > 2 || size_cells == 0 || size_cells > 2)
        return;

    for (ULONG pos = 0; pos + entry <= count; pos += entry)
    {
        if (address_cells == 2 && reg[pos] != 0)
            continue;
        if (size_cells == 2 && reg[pos + address_cells] != 0)
            continue;

        function(reg[pos + address_cells - 1], reg[pos + entry - 1]);
    }
}
