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
#include "main.h"
#include "output.h"
#include "scan.h"
#include "update.h"

#define TEMPLATE "TO/K,SECTION/S,UPDATE/S"

#define DEFAULT_CONFIG "ENVARC:MMU-Configuration"

enum {
    ARG_TO,
    ARG_SECTION,
    ARG_UPDATE,
    ARG_COUNT
};

extern struct ExecBase *SysBase;
struct DosLibrary *DOSBase;

static const char version[] __attribute__((used)) = VERSION_STRING;

static BPTR output_file;
static int write_error;

void writeOutput(const char *text, uint32_t length)
{
    if (length && Write(output_file, (APTR)text, length) != (LONG)length)
        write_error = 1;
}

void setOutputFile(BPTR file)
{
    output_file = file;
}

int takeWriteError(void)
{
    int error = write_error;

    write_error = 0;
    return error;
}

static int writeNew(const LONG *args)
{
    int result = RETURN_OK;

    if (args[ARG_TO])
    {
        BPTR file = Open((CONST_STRPTR)args[ARG_TO], MODE_NEWFILE);

        if (file == 0)
        {
            PrintFault(IoErr(), (CONST_STRPTR)args[ARG_TO]);
            return RETURN_ERROR;
        }

        setOutputFile(file);
        writeConfig(version + sizeof("$VER: ") - 1, args[ARG_SECTION] != 0);

        if (takeWriteError())
        {
            PrintFault(IoErr(), (CONST_STRPTR)args[ARG_TO]);
            result = RETURN_ERROR;
        }

        Close(file);
    }
    else
        writeConfig(version + sizeof("$VER: ") - 1, args[ARG_SECTION] != 0);

    return result;
}

static int run(const LONG *args)
{
    setOutputFile(Output());

    if (!openResources())
    {
        putString("MakeMMUConfig: devicetree.resource or its /emu68 node is missing, not running on Emu68?\n");
        return RETURN_FAIL;
    }

    scanAreas();

    if (args[ARG_UPDATE])
        return updateConfig(args[ARG_TO] ? (const char *)args[ARG_TO] : DEFAULT_CONFIG,
                            version + sizeof("$VER: ") - 1);

    return writeNew(args);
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
