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
        if (file_size < 0)
            return false;

        file.seekg(0, std::ios::beg);

        buffer.resize(static_cast<size_t>(file_size), '\0');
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
