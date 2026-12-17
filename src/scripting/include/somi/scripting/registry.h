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

#ifndef NSSOMI_LUA_REGISTRY_H
#define NSSOMI_LUA_REGISTRY_H

#include <string>

class OFCondition;

namespace somi
{

namespace lua
{

class Interpreter;

// registry of lua scripts
class Registry
{
public:
    /** get lua script
     * @param name    - input, string, name of the script
     * @param out     - output, string, text of the requested script
     * @return EC_Normal or error status
     */
    virtual OFCondition getScript(const std::string& name, std::string& out);

    /** load script into interpreter vm
     * @param inter    - input, interpreter
     * @param name     - input, string, module name
     * @return EC_Normal or error status
     */
    virtual OFCondition loadScript(Interpreter& inter, std::string name);

    virtual ~Registry()
    {
    }
};

}
}
#endif
