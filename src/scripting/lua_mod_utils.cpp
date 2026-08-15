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

#include <somi/scripting/interpreter.h>
#include <somi/utils/sysutils.h>
#include <stddef.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <regex>
#include <vector>

#include "lua_mod_utils.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int runLuaScriptSafely(lua_State* L);

namespace somi
{

namespace lua
{

ModuleUtils::ModuleUtils()
{
    m_class_methods = {
        { "exec", runLuaScriptSafely },
    };
}

std::vector<std::string> ModuleUtils::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Utils" };
}

}
}

static int runLuaScriptSafely(lua_State* L)
{
    int argc = lua_gettop(L);

    // 1. Parse and check out the script name
    std::string scriptName = luaL_checkstdstring(L, 1);
    if (!scriptName.length())
    {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushfstring(L, "Invalid input script name '%s'", scriptName.c_str());
        return 3;
    }

    std::regex scriptNameExpr("[a-zA-Z0-9_\\-]+");
    if (!std::regex_match(scriptName, scriptNameExpr))
    {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushfstring(L, "Invalid symbol(s) in the input script name: '%s'", scriptName.c_str());
        return 3;
    }


#ifdef _MSC_VER
    // First, suppose that the file has .exe-extension
    // Add extension and system path to the utilities folder
    std::string exeScript(scriptName);
    exeScript.append(".exe");
    exeScript.insert(0, "c:\\somi\\bin\\somi_");  // !!! Check out the addition of 'c:\'
    // Checking out the file existance
    if (!somi::fsutil::pathExists(exeScript, 1))
    {
        // If it doesnot exist, then either the path is wrong or the file has .cmd extension
        std::string cmdScript(scriptName);
        cmdScript.append(".cmd");
        cmdScript.insert(0, "c:\\somi\\bin\\somi_");  // !!! Check out the addition of 'c:\'
        if (somi::fsutil::pathExists(cmdScript, 1))
        {
            cmdScript.insert(0, "cmd.exe /C ");
            scriptName = cmdScript;
        }
        else
        {
            lua_pushnil(L);
            lua_pushnil(L);
            lua_pushfstring(L, "External program file is not found: '%s'", cmdScript.c_str());
            return 3;
        }
    }
    else
    {
        scriptName = exeScript;
    }
#else
    scriptName.insert(0, "/usr/bin/somi_");
#endif

    // 2. parse and check out the parameter values
    std::vector<std::string> scriptParams;
    for (int n = 2; n <= argc; n++)
    {
        std::string param = luaL_checkstdstring(L, n);
        if (!param.length())
        {
            return luaL_error(L, "Invalid value of the %d-th input parameter - '%s'", n, param.c_str());
        }
        scriptParams.push_back(param);
    }

    // 3. Run the script defined in the input parameter
    std::vector<char*> argv;
    argv.reserve(scriptParams.size() + 2);
    // It's very dangerous const_cast!
    // But we can think that exec will not change our local data or params
    argv.push_back(const_cast<char*>(scriptName.c_str()));
    std::transform(scriptParams.cbegin(),
        scriptParams.cend(),
        std::back_inserter(argv),
        [](const auto& s)
        {
            return const_cast<char*>(s.c_str());
        });
    argv.push_back(nullptr);

    // 4. Increase the global timeout value for the case if script takes much time to execute
    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);
    if (interp)
        interp->setExecutionTimeout(70);

    // 5. Run the script and limit its internal execution time to N seconds maximum
    int nExecTout = 60;  // in seconds
    std::string convStdout, convStderr;
    int resStatus = -1;
    if (!exec_stdio(
            nExecTout,
            reinterpret_cast<const char*>(scriptName.c_str()),
            argv.data(),
            [](unsigned char*, size_t)
            {
                // nothing to say convertor
                return 0;
            },
            [&convStdout](unsigned char* buf, size_t num)
            {
                // collect converter stdout to string
                convStdout.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            [&convStderr](unsigned char* buf, size_t num)
            {
                // collect converter stderr to string
                convStderr.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            resStatus))
    {
        lua_pushinteger(L, resStatus);
        lua_pushstring(L, convStdout.c_str());
        lua_pushstring(L, convStderr.c_str());
        return 3;
    }

    lua_pushinteger(L, resStatus);
    lua_pushstring(L, convStdout.c_str());
    lua_pushstring(L, convStderr.c_str());

    return 3;
}
