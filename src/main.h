/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef MAIN_H
#define MAIN_H

#include <dos/dos.h>

/* File used by writeOutput(). Call flushOutput() before changing it */
void setOutputFile(BPTR file);

/* Returns 1 if a write has failed since the last call */
int takeWriteError(void);

#endif /* MAIN_H */
