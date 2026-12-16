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

#ifndef NSSOMI_LUA_DISK_REGISTRY_H
#define NSSOMI_LUA_DISK_REGISTRY_H

#include <somi/scripting/registry.h>
#include <list>
#include <string>

namespace somi
{

namespace lua
{

class Interpreter;

// access to scripts stored in our standard disk paths
class DiskRegistry : public Registry
{
public:
    /** constructor
     * @param folders - list of strings, names of folders to find scripts
     */
    DiskRegistry(std::list<std::string> folders);

    /** get lua script
     * @param name    - input, string, name of the script
     * @param out     - output, string, text of the requested script
     * @return EC_Normal or error status
     */
    OFCondition getScript(const std::string& name, std::string& out) override;

    /** load script into interpreter vm
     * @param inter    - input, interpreter
     * @param name     - input, string, module name
     * @return EC_Normal or error status
     */
    OFCondition loadScript(Interpreter& inter, std::string name) override;

    /** encode input module name to protect against path injection
     * this function escapes (%XX) any symbol except [0-9A-Za-z._\-~]
     * @param name  - string, module name
     * @return string, encoded name
     */
    static std::string encodeScriptName(std::string name);

private:
    /// names of folders to find scripts
    std::list<std::string> m_folders;
};

}
}
#endif
