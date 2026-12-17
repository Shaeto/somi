/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <somi/scripting/disk_registry.h>
#include <somi/scripting/interpreter.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <sys/stat.h>
#include <somi/error.h>
#include <errno.h>
#include <stdio.h>
#include <filesystem>

#include "error.h"

#if defined(WIN32) || defined(WIN64)
// Copied from linux libc sys/stat.h:
#define S_ISREG(m) (((m) &S_IFMT) == S_IFREG)
#define S_ISDIR(m) (((m) &S_IFMT) == S_IFDIR)
#endif

namespace somi
{

namespace lua
{

DiskRegistry::DiskRegistry(std::list<std::string> folders) : m_folders(folders)
{
}

OFCondition DiskRegistry::getScript(const std::string& name, std::string& out)
{
#ifdef _MSC_VER
    struct __stat64 st;
#else
    struct stat st;
#endif

    for (const auto& f : m_folders)
    {
        std::string filename = f;

        if (!filename.empty() && filename.back() != std::filesystem::path::preferred_separator)
            filename += std::filesystem::path::preferred_separator;

        filename += encodeScriptName(name) + ".dsyscr";

#ifdef _MSC_VER
        if (_stat64(filename.c_str(), &st) == 0)
        {
            if (_S_IFREG == (_S_IFREG & st.st_mode))
#else
        if (stat(filename.c_str(), &st) == 0)
        {
            if (S_ISREG(st.st_mode))
#endif
            {
                FILE* fin = fopen(filename.c_str(), "r");
                if (!fin)
                {
                    return makeOFCondition(OFM_somiscript,
                        EScriptCond_LoadFileFailed,
                        OF_error,
                        ("Failed to load script file from " + filename + ", errno=" + std::to_string(errno)).c_str());
                }

                char buf[4096];
                size_t avail;
                do
                {
                    avail = fread(buf, 1, sizeof(buf), fin);
                    if (avail > 0)
                        out.append(buf, avail);
                } while (avail == sizeof(buf));

                fclose(fin);

                return EC_Normal;
            }
        }
    }
    return EC_ItemNotFound;
}

OFCondition DiskRegistry::loadScript(Interpreter& inter, std::string name)
{
    std::string chunk;

    OFCondition cond = getScript(name, chunk);
    if (!cond.good())
        return cond;

    return inter.loadString(chunk, name);
}

std::string DiskRegistry::encodeScriptName(std::string name)
{
    size_t n = name.length(), i;

    // most of names do not require encoding
    for (i = 0; i < n; i++)
    {
        char c = name[i];

        if (!((c >= '0' && c <= '9') || (c == '.') || (c == '_') || (c == '-') || (c == '~') || (c >= 'a' && c <= 'z')
                || (c >= 'A' && c <= 'Z')))
            break;
    }

    if (i == n)
        return name;

    static const char* hex = "0123456789ABCDEF";
    std::string s;

    s.reserve(n);

    if (i)
    {
        s.append(name, 0, i);
    }

    for (; i < n; i++)
    {
        char c = name[i];

        if ((c >= '0' && c <= '9') || (c == '.') || (c == '_') || (c == '-') || (c == '~') || (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z'))
        {
            s += c;
        }
        else
        {
            s += '%';
            s += hex[(c >> 4) & 0xf];
            s += hex[c & 0xf];
        }
    }

    return s;
}

}
}