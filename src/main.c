/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include <exec/types.h>
#include <exec/execbase.h>
#include <dos/dos.h>
#include <dos/rdargs.h>

#include <proto/exec.h>
#include <proto/dos.h>

#include "config.h"
#include "output.h"
#include "scan.h"

#define TEMPLATE "TO/K,SECTION/S"

enum {
    ARG_TO,
    ARG_SECTION,
    ARG_COUNT
};

extern struct ExecBase *SysBase;
struct DosLibrary *DOSBase;

static const char version[] __attribute__((used)) = VERSION_STRING;

static BPTR output_file;

void writeOutput(const char *text, uint32_t length)
{
    Write(output_file, (APTR)text, length);
}

static int run(const LONG *args)
{
    if (!openResources())
    {
        PutStr((CONST_STRPTR)"MakeMMUConfig: devicetree.resource or its /emu68 node is missing, not running on Emu68?\n");
        return RETURN_FAIL;
    }

    if (args[ARG_TO])
    {
        output_file = Open((CONST_STRPTR)args[ARG_TO], MODE_NEWFILE);

        if (output_file == 0)
        {
            PrintFault(IoErr(), (CONST_STRPTR)args[ARG_TO]);
            return RETURN_ERROR;
        }
    }
    else
        output_file = Output();

    scanAreas();
    writeConfig(version + sizeof("$VER: ") - 1, args[ARG_SECTION] != 0);

    if (args[ARG_TO])
        Close(output_file);

    return RETURN_OK;
}

int main(void)
{
    LONG args[ARG_COUNT] = { 0 };
    struct RDArgs *rdargs;
    int result = RETURN_FAIL;

    DOSBase = (struct DosLibrary *)OpenLibrary((CONST_STRPTR)"dos.library", 37);

    if (DOSBase == NULL)
        return RETURN_FAIL;

    rdargs = ReadArgs((CONST_STRPTR)TEMPLATE, args, NULL);

    if (rdargs)
    {
        result = run(args);
        FreeArgs(rdargs);
    }
    else
        PrintFault(IoErr(), (CONST_STRPTR)"MakeMMUConfig");

    CloseLibrary((struct Library *)DOSBase);

    return result;
}
