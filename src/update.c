/*
    Copyright © 2026 Michal Schulz <michal.schulz@gmx.de>
    https://github.com/michalsc

    This Source Code Form is subject to the terms of the
    Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed
    with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>

#include <proto/exec.h>
#include <proto/dos.h>

#include "config.h"
#include "main.h"
#include "output.h"
#include "regions.h"
#include "update.h"

#define MAX_NAME 256

struct Section {
    ULONG start;            /* first byte of the start line */
    ULONG end;              /* first byte after the end line */
    int   starts;
    int   ends;
};

static int startsWith(const char *s, const char *end, const char *prefix)
{
    while (*prefix)
    {
        if (s == end || *s++ != *prefix++)
            return 0;
    }

    return 1;
}

static int equalsNoCase(const char *s, const char *end, const char *word)
{
    while (*word)
    {
        char c = (s < end) ? *s++ : 0;

        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != *word++)
            return 0;
    }

    return s == end;
}

static int makeName(char *buffer, const char *name, const char *suffix)
{
    int i = 0;

    while (*name && i < MAX_NAME - 1)
        buffer[i++] = *name++;
    while (*suffix && i < MAX_NAME - 1)
        buffer[i++] = *suffix++;
    buffer[i] = 0;

    return *name == 0 && *suffix == 0;
}

/* Whole file in memory, NUL terminated. Returns NULL and length 0 if the file does not exist */
static char *readFile(const char *name, ULONG *length, int *error)
{
    BPTR file = Open((CONST_STRPTR)name, MODE_OLDFILE);
    char *buffer;
    LONG size;

    *length = 0;
    *error = 0;

    if (file == 0)
    {
        if (IoErr() != ERROR_OBJECT_NOT_FOUND)
            *error = 1;
        return NULL;
    }

    Seek(file, 0, OFFSET_END);
    size = Seek(file, 0, OFFSET_BEGINNING);

    buffer = (size >= 0) ? AllocVec(size + 1, MEMF_ANY) : NULL;

    if (buffer == NULL || Read(file, buffer, size) != size)
    {
        if (buffer)
            FreeVec(buffer);
        Close(file);
        *error = 1;
        return NULL;
    }

    Close(file);
    buffer[size] = 0;
    *length = size;

    return buffer;
}

static void findSection(const char *text, ULONG length, struct Section *section)
{
    ULONG pos = 0;

    section->start = section->end = 0;
    section->starts = section->ends = 0;

    while (pos < length)
    {
        ULONG next = pos;

        while (next < length && text[next] != '\n')
            next++;
        if (next < length)
            next++;

        if (startsWith(&text[pos], &text[length], SECTION_START))
        {
            if (section->starts++ == 0)
                section->start = pos;
        }
        else if (startsWith(&text[pos], &text[length], SECTION_END))
        {
            if (section->ends++ == 0)
                section->end = next;
        }

        pos = next;
    }
}

static const char *skipSpaces(const char *s, const char *end)
{
    while (s < end && (*s == ' ' || *s == '\t'))
        s++;
    return s;
}

static const char *wordEnd(const char *s, const char *end)
{
    while (s < end && *s != ' ' && *s != '\t' && *s != ';' && *s != '\n' && *s != '\r')
        s++;
    return s;
}

/* Hexadecimal number as mmu.library reads it, with or without $ or 0x */
static int parseHex(const char *s, const char *end, ULONG *value)
{
    ULONG v = 0;

    if (s < end && *s == '$')
        s++;
    else if (end - s > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2;

    if (s == end)
        return 0;

    while (s < end)
    {
        char c = *s++;

        if (c >= '0' && c <= '9')
            v = (v << 4) | (c - '0');
        else if (c >= 'a' && c <= 'f')
            v = (v << 4) | (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            v = (v << 4) | (c - 'A' + 10);
        else
            return 0;
    }

    *value = v;
    return 1;
}

/* FROM and LENGTH of a SetCacheMode line, by keyword or by position */
static int parseSetCacheMode(const char *s, const char *end, ULONG *from, ULONG *size)
{
    const char *word = skipSpaces(s, end);
    const char *stop = wordEnd(word, end);
    int have_from = 0, have_size = 0;

    if (!equalsNoCase(word, stop, "setcachemode"))
        return 0;

    for (;;)
    {
        word = skipSpaces(stop, end);
        stop = wordEnd(word, end);

        if (word == stop)
            break;

        if (equalsNoCase(word, stop, "from") || equalsNoCase(word, stop, "address"))
        {
            word = skipSpaces(stop, end);
            stop = wordEnd(word, end);
            have_from = parseHex(word, stop, from);
        }
        else if (equalsNoCase(word, stop, "length") || equalsNoCase(word, stop, "size"))
        {
            word = skipSpaces(stop, end);
            stop = wordEnd(word, end);
            have_size = parseHex(word, stop, size);
        }
        else if (!have_from && parseHex(word, stop, from))
            have_from = 1;
        else if (!have_size && parseHex(word, stop, size))
            have_size = 1;
    }

    return have_from && have_size && *size != 0;
}

/* Lines of the user which set up an area of the Emu68 section, too */
static void reportOverlaps(const char *text, ULONG from_pos, ULONG to_pos, int after, int *reported)
{
    ULONG pos = from_pos;

    while (pos < to_pos)
    {
        ULONG next = pos;
        ULONG from, size;

        while (next < to_pos && text[next] != '\n')
            next++;

        if (parseSetCacheMode(&text[pos], &text[next], &from, &size))
        {
            for (uint32_t i = 0; i < regionCount(); i++)
            {
                const struct Region *region = getRegion(i);

                if (from <= region->base + region->size - 1 && region->base <= from + size - 1)
                {
                    if (!*reported)
                    {
                        putString("Lines outside of the Emu68 section which set up the same areas:\n");
                        *reported = 1;
                    }

                    putString("  ");
                    for (ULONG p = pos; p < next && text[p] != '\r'; p++)
                        putChar(text[p]);
                    putString(after ? "\n    comes after the section and overrides " :
                                      "\n    comes before the section and is overridden by ");
                    putString(region->name);
                    putChar('\n');
                }
            }
        }

        pos = next + 1;
    }
}

static int writeFile(const char *name, const char *text, ULONG length, const struct Section *section,
                     const char *version)
{
    BPTR file = Open((CONST_STRPTR)name, MODE_NEWFILE);
    int ok;

    if (file == 0)
        return 0;

    setOutputFile(file);

    if (text == NULL)
    {
        /* No file yet: the whole template */
        writeConfig(version, 0);
    }
    else if (section->starts)
    {
        writeOutput(text, section->start);
        writeConfig(version, 1);
        writeOutput(text + section->end, length - section->end);
    }
    else
    {
        /* Appended, so that no older line overrides the Emu68 areas */
        writeOutput(text, length);
        if (length && text[length - 1] != '\n')
            putChar('\n');
        putChar('\n');
        writeConfig(version, 1);
    }

    flushOutput();
    ok = !takeWriteError();
    setOutputFile(Output());

    return Close(file) && ok;
}

int updateConfig(const char *name, const char *version)
{
    char new_name[MAX_NAME], backup_name[MAX_NAME];
    struct Section section = { 0 };
    ULONG length;
    int error, reported = 0;
    char *text;

    if (!makeName(new_name, name, ".new") || !makeName(backup_name, name, ".bak"))
    {
        PutStr((CONST_STRPTR)"MakeMMUConfig: name of the file is too long\n");
        return RETURN_FAIL;
    }

    text = readFile(name, &length, &error);
    if (error)
    {
        PrintFault(IoErr(), (CONST_STRPTR)name);
        return RETURN_FAIL;
    }

    if (text)
    {
        findSection(text, length, &section);

        if (section.starts > 1 || section.ends > 1 || section.starts != section.ends ||
            (section.starts && section.end <= section.start))
        {
            PutStr((CONST_STRPTR)"MakeMMUConfig: the Emu68 section of the file is broken (start or end line missing "
                                 "or twice), nothing changed\n");
            FreeVec(text);
            return RETURN_ERROR;
        }
    }

    if (!writeFile(new_name, text, length, &section, version))
    {
        PrintFault(IoErr(), (CONST_STRPTR)new_name);
        DeleteFile((CONST_STRPTR)new_name);
        if (text)
            FreeVec(text);
        return RETURN_FAIL;
    }

    if (text)
    {
        DeleteFile((CONST_STRPTR)backup_name);

        if (!Rename((CONST_STRPTR)name, (CONST_STRPTR)backup_name))
        {
            PrintFault(IoErr(), (CONST_STRPTR)name);
            FreeVec(text);
            return RETURN_FAIL;
        }
    }

    if (!Rename((CONST_STRPTR)new_name, (CONST_STRPTR)name))
    {
        PrintFault(IoErr(), (CONST_STRPTR)new_name);
        if (text)
            FreeVec(text);
        return RETURN_FAIL;
    }

    putString(text == NULL ? "Written: " : section.starts ? "Section replaced in " : "Section added to ");
    putString(name);
    putChar('\n');

    if (text)
    {
        if (section.starts)
        {
            reportOverlaps(text, 0, section.start, 0, &reported);
            reportOverlaps(text, section.end, length, 1, &reported);
        }
        else
            reportOverlaps(text, 0, length, 0, &reported);

        putString("The old file is ");
        putString(backup_name);
        putChar('\n');
        FreeVec(text);
    }

    flushOutput();

    return reported ? RETURN_WARN : RETURN_OK;
}
