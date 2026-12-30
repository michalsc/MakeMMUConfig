/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef CONFIG_H
#define CONFIG_H

/*
    Writes the MMU-Configuration for the areas found by scanAreas(). With section_only the
    header and ClearTTx are left out, so that the text can be appended to another file.
*/
void writeConfig(const char *version, int section_only);

#endif /* CONFIG_H */
