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
    OFCondition getScript(std::string name, std::string& out) override;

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
