/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include <exec/types.h>
#include <exec/execbase.h>
#include <dos/dosextens.h>
#include <workbench/startup.h>

#include <proto/exec.h>

struct ExecBase *SysBase;

int main(void);

/* This is a CLI tool. If it is started from Workbench, it only replies the message */
int __attribute__((used)) _start(void)
{
    struct Process *process;

    SysBase = *(struct ExecBase **)4;
    process = (struct Process *)SysBase->ThisTask;

    if (process->pr_CLI == 0)
    {
        struct Message *message;

        WaitPort(&process->pr_MsgPort);
        message = GetMsg(&process->pr_MsgPort);
        Forbid();
        ReplyMsg(message);

        return RETURN_OK;
    }

    return main();
}
