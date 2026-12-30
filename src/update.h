/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef UPDATE_H
#define UPDATE_H

/*
    Replaces the Emu68 section of an existing MMU-Configuration, or adds it at the end if the
    file has none. Everything outside of the section stays as it is. A missing file is written
    as a whole template. The old file is kept with .bak appended to its name.
    Returns an AmigaOS return code.
*/
int updateConfig(const char *name, const char *version);

#endif /* UPDATE_H */
