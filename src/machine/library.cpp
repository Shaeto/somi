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

#include <somi/machine/library.h>
#include <somi/machine.h>
#include <memory>

namespace somi
{

namespace machine
{

/// global definitions
static std::unique_ptr<somi::Machine> g_machine;

bool Init(const std::string& var_db_path)
{
    if (g_machine == nullptr)
    {
        g_machine = std::make_unique<somi::Machine>(var_db_path);
        if (g_machine == nullptr)
            return false;
    }
    return true;
}

void Free()
{
    if (g_machine != nullptr)
    {
        g_machine.reset();
    }
}

somi::Machine* getMachine()
{
    return g_machine.get();
}

}
}