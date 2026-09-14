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

#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <somi/vendor.h>

int main(int argc, char* argv[])
{
    if (argc > 1 && !strcmp(argv[1], "--support"))
    {
        char** new_argv = reinterpret_cast<char**>(malloc(sizeof(char*) * (argc + 2)));
        if (new_argv == nullptr)
            return -1;

        new_argv[0] = const_cast<char*>("/bin/sh");
        new_argv[1] = const_cast<char*>("-c");

        for (int i = 2; i < argc; i++)
        {
            new_argv[i] = argv[i];
        }
        new_argv[argc + 1] = 0;

        int r = execv(new_argv[0], new_argv);
        free(new_argv);

        return r;
    }

    char** new_argv = reinterpret_cast<char**>(malloc(sizeof(char*) * (argc + 2)));
    if (new_argv == nullptr)
        return -1;

    new_argv[0] = const_cast<char*>("/usr/bin/perl");
    new_argv[1] = const_cast<char*>("-U");
    new_argv[2] = const_cast<char*>("/usr/share/" VENDOR_SPECIFIC_PATH "/web/syssettings.pl");

    for (int i = 1; i < argc; i++)
    {
        new_argv[i + 2] = argv[i];
    }
    new_argv[argc + 2] = 0;

    int r = execv(new_argv[0], new_argv);
    free(new_argv);

    return r;
}
