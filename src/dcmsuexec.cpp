/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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
