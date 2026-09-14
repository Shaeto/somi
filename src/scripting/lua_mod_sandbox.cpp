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

#include <somi/scripting/interpreter.h>
#include <somi/utils/strutil.h>
#include <somi/utils/fsutils.h>
#include <stdlib.h>
#include <string.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>

#include "lua_mod_sandbox.h"
#include "lauxlib.h"

#ifndef _MSC_VER
#include <unistd.h>
#else
#include <Windows.h>
#endif

#include <filesystem>
#include <vector>

static void BuildSandboxFence(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleSandbox::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Sandbox";

ModuleSandbox::ModuleSandbox(std::string sandbox_path) : m_sandbox_path(sandbox_path)
{
}

void ModuleSandbox::onRegister(lua_State* l) const
{
    BuildSandboxFence(l);
}

std::vector<std::string> ModuleSandbox::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Sandbox" };
}

}
}

static std::string getSandboxBasePath(lua_State* L)
{
    const somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter)
    {
        auto m = inter->getModule(somi::lua::ModuleSandbox::CLASS_TYPE);

        if (m)
            // very very very bad
            return (reinterpret_cast<const somi::lua::ModuleSandbox*>(m))->getSandboxPath();
    }

    // fallback to unix default sandbox path
    return "/var/lib/" VENDOR_SPECIFIC_PATH "/sandbox";
}

static std::string sandboxFilePath(lua_State* L, const std::string& filepath)
{
    std::string s_path;

    if (!filepath.length())
        return s_path;

    std::vector<std::string> r_filepath;

    somi::strutil::Tokenizer tkz(filepath, "/\\");
    while (tkz.nextToken())
    {
        std::string token = tkz.getToken();

        if (token == ".") {}
        else if (token == "..")
        {
            if (r_filepath.size() == 0)
                return s_path;
            r_filepath.pop_back();
        }
        else
        {
            r_filepath.push_back(token);
        }
    }

    if (r_filepath.size())
    {
        std::string r_path;
        for (auto const& x : r_filepath)
        {
            r_path += std::filesystem::path::preferred_separator + x;
        }

        s_path = getSandboxBasePath(L);

        if (r_path.starts_with(s_path))
        {
            s_path = r_path;
        }
        else
        {
            s_path += r_path;
        }
    }

    return s_path;
}

static int sand_disabled(lua_State* L)
{
    luaL_error(L, "disabled functionality");

    return 0;
}

static int sand_os_exists(lua_State* L)
{
    std::string filename = luaL_checkstring(L, 1);

    std::string s_filename = sandboxFilePath(L, filename);
    if (!filename.length() || !s_filename.length())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "invalid file path %s", filename.c_str());
        return 2;
    }

    lua_pushboolean(L, somi::fsutil::pathExists(s_filename));

    return 1;
}

static int sand_os_mkdir(lua_State* L)
{
    std::string filename = luaL_checkstring(L, 1);

    std::string s_filename = sandboxFilePath(L, filename);
    if (!filename.length() || !s_filename.length())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "invalid file path %s", filename.c_str());
        return 2;
    }

    lua_pushboolean(L, somi::fsutil::makeDirectory(s_filename + std::filesystem::path::preferred_separator));

    return 1;
}

static int sand_os_remove(lua_State* L)
{
    int nargs = lua_gettop(L);
    std::string filename = luaL_checkstring(L, 1);

    std::string s_filename = sandboxFilePath(L, filename);
    if (!filename.length() || !s_filename.length())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "invalid file path %s", filename.c_str());
        return 2;
    }

    lua_pushlstring(L, s_filename.c_str(), s_filename.length());
    lua_replace(L, 1);

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static int sand_os_rename(lua_State* L)
{
    int nargs = lua_gettop(L);
    std::string oldname = luaL_checkstring(L, 1);
    std::string newname = luaL_checkstring(L, 2);

    std::string s_oldname = sandboxFilePath(L, oldname);
    if (!oldname.length() || !s_oldname.length())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "invalid oldname %s (%s)", oldname.c_str(), s_oldname.c_str());
        return 2;
    }

    std::string s_newname = sandboxFilePath(L, newname);
    if (!newname.length() || !s_newname.length())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "invalid newname %s", newname.c_str());
        return 2;
    }

    lua_pushlstring(L, s_oldname.c_str(), s_oldname.length());
    lua_replace(L, 1);

    lua_pushlstring(L, s_newname.c_str(), s_newname.length());
    lua_replace(L, 2);

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static int sand_os_tmpname(lua_State* L)
{
    char b[4096];
#ifndef _MSC_VER
    std::string s_tmpname = sandboxFilePath(L, "/lua_XXXXXX");
    if (!s_tmpname.length())
    {
        lua_pushnil(L);
        return 1;
    }

    strncpy(b, s_tmpname.c_str(), s_tmpname.length());
    b[4095] = 0;

    int e = mkstemp(b);
    if (e != -1)
        ::close(e);

    if (e == -1)
    {
        lua_pushnil(L);
        return 1;
    }
#else
    std::string s_tmpname = getSandboxBasePath(L);
    if (!s_tmpname.length())
    {
        lua_pushnil(L);
        return 1;
    }

    if (GetTempFileName(s_tmpname.c_str(), "LUA", 0, b) == 0)
    {
        lua_pushnil(L);
        return 1;
    }
#endif
    lua_pushstring(L, b);

    return 1;
}

static int sand_io_open(lua_State* L)
{
    int nargs = lua_gettop(L);

    std::string filename = luaL_checkstring(L, 1);

    std::string s_filename = sandboxFilePath(L, filename);
    if (!filename.length() || !s_filename.length())
    {
        return 0;
    }

    lua_pushlstring(L, s_filename.c_str(), s_filename.length());
    lua_replace(L, 1);

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static int sand_io_lines(lua_State* L)
{
    int nargs = lua_gettop(L);

    if (nargs >= 1)
    {
        std::string filename = luaL_checkstring(L, 1);

        std::string s_filename = sandboxFilePath(L, filename);
        if (!filename.length() || !s_filename.length())
        {
            luaL_error(L, "invalid filename '%s'", filename.c_str());
        }
        lua_pushlstring(L, s_filename.c_str(), s_filename.length());
        lua_replace(L, 1);
    }

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static int sand_io_input(lua_State* L)
{
    int nargs = lua_gettop(L);

    if (nargs >= 1)
    {
        std::string filename = luaL_checkstring(L, 1);

        std::string s_filename = sandboxFilePath(L, filename);
        if (!filename.length() || !s_filename.length())
        {
            luaL_error(L, "invalid filename '%s'", filename.c_str());
        }
        lua_pushlstring(L, s_filename.c_str(), s_filename.length());
        lua_replace(L, 1);
    }

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static int sand_io_output(lua_State* L)
{
    int nargs = lua_gettop(L);

    if (nargs >= 1)
    {
        std::string filename = luaL_checkstring(L, 1);

        std::string s_filename = sandboxFilePath(L, filename);
        if (!filename.length() || !s_filename.length())
        {
            luaL_error(L, "invalid filename '%s'", filename.c_str());
        }
        lua_pushlstring(L, s_filename.c_str(), s_filename.length());
        lua_replace(L, 1);
    }

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, -(nargs + 1));

    lua_call(L, nargs, LUA_MULTRET);

    return lua_gettop(L);
}

static struct sandbox_CFunction
{
    const char* lib;
    const char* function;
    lua_CFunction new_f;
} sandbox_functions[] = {
    { "os", "execute", sand_disabled },
    { "os", "exit", sand_disabled },
    { "os", "setlocale", sand_disabled },
    { "os", "getenv", sand_disabled },
    { "os", "remove", sand_os_remove },
    { "os", "rename", sand_os_rename },
    { "os", "tmpname", sand_os_tmpname },
    { "os", "mkdir", sand_os_mkdir },
    { "os", "exists", sand_os_exists },

    { "io", "open", sand_io_open },
    { "io", "input", sand_io_input },
    { "io", "output", sand_io_output },
    { "io", "lines", sand_io_lines },
    { "io", "popen", sand_disabled },
    { "io", "pclose", sand_disabled },
};

static void BuildSandboxFence(lua_State* L)
{
    for (size_t i = 0; i < sizeof(sandbox_functions) / sizeof(sandbox_CFunction); i++)
    {
        lua_getglobal(L, sandbox_functions[i].lib);
        if (!lua_isnil(L, -1))
        {
            lua_getfield(L, -1, sandbox_functions[i].function);
            if (!lua_isnil(L, -1))
            {
                lua_pushvalue(L, -1);
                lua_pushcclosure(L, sandbox_functions[i].new_f, 1);
                lua_setfield(L, -3, sandbox_functions[i].function);
                lua_pop(L, 1);
            }
            else
            {
                lua_pop(L, 1);
                const luaL_Reg l[] = { { sandbox_functions[i].function, sandbox_functions[i].new_f }, { NULL, NULL } };
                luaL_setfuncs(L, l, 0);
                continue;
            }
        }
        lua_pop(L, 1);
    }
}
