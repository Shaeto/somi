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

#include <somi/tests/test.h>
#include <fstream>
#include <filesystem>
#include <exception>
#include <functional>
#include <list>
#include <string>
#include <vector>

namespace somi
{

namespace test
{

int Manager::run(std::function<void()> begin, std::function<void()> end) const
{
    int r = 0;

    if (begin)
        begin();

    for (const auto& t : tests)
    {
        if (t->run(args, *this))
            r = 1;
    }

    if (end)
        end();

    return r;
}

std::string Manager::dataPath() const
{
    std::string data_folder = "data";

    if (args.size() >= 2)
    {
        data_folder = args[1];
    }
    return data_folder;
}

std::string Manager::readDataFile(const std::string& filename) const
{
    std::string s;

    if (!readDataFile(filename, s))
        return "";
    return s;
}

bool Manager::readDataFile(const std::string& filename, std::string& buffer) const
{
    try
    {
        std::string file_path = dataPath() + std::filesystem::path::preferred_separator + filename;

        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return false;

        std::streamsize file_size;
        file.seekg(0, std::ios::end);
        file_size = file.tellg();

        file.seekg(0, std::ios::beg);

        buffer.resize(file_size, '\0');
        file.read(buffer.data(), file_size);

        if (!file)
            return false;
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

Manager& manager()
{
    static Manager g_testmanager;
    return g_testmanager;
}

}
}
