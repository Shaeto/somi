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
#include <somi/scripting/module.h>
#include <somi/scripting/context.h>
#include <somi/scripting/lua.h>
#include <somi/error.h>
#include <dcmtk/ofstd/ofcond.h>
#include <string.h>
#include <somi/data/container.h>
#include <somi/deque.h>
#include <somi/logfactory.h>
#include <algorithm>
#include <cstdio>
#include <istream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "error.h"

static int traceback(lua_State* L);

namespace somi
{

namespace lua
{

#if 0
static void _stack_trace(lua_State *L)
{
    const char *msg = "";
    luaL_traceback(L, L, msg, 1);
    fprintf(stderr, "%s\n", lua_tostring(L, -1));
}
#endif

[[maybe_unused]] static void dumpstack(lua_State* L)
{
    int top = lua_gettop(L);
    for (int i = 1; i <= top; i++)
    {
        printf("%d\t%s\t", i, luaL_typename(L, i));
        switch (lua_type(L, i))
        {
            case LUA_TNUMBER:
                printf("%g\n", lua_tonumber(L, i));
                break;
            case LUA_TSTRING:
                printf("%s\n", lua_tostring(L, i));
                break;
            case LUA_TBOOLEAN:
                printf("%s\n", (lua_toboolean(L, i) ? "true" : "false"));
                break;
            case LUA_TNIL:
                printf("%s\n", "nil");
                break;
            default:
                printf("%p\n", lua_topointer(L, i));
                break;
        }
    }
}

static void register_class(lua_State* L,
    std::string class_name,
    const std::vector<Module::method>& class_table,
    const std::vector<Module::method>& meta_table)
{
    // split class path to components
    std::vector<std::string> class_path;
    std::string::size_type pos1 = 0;
    while (pos1 != std::string::npos)
    {
        std::string::size_type pos2 = class_name.find('.', pos1);

        if (pos2 == std::string::npos)
        {
            class_path.push_back(class_name.substr(pos1));
            pos1 = std::string::npos;
        }
        else
        {
            class_path.push_back(class_name.substr(pos1, pos2 - pos1));
            pos1 = pos2 + 1;
            if (pos1 >= class_name.length())
                pos1 = std::string::npos;
        }
    }

    // register all class path components as a tree
    for (std::size_t i = 0; i < class_path.size(); i++)
    {
        if (i == 0)
        {
            lua_getglobal(L, class_path[i].c_str());
            if (lua_isnil(L, -1))
            {
                lua_pop(L, 1);

                if (i == (class_path.size() - 1))
                {
                    lua_createtable(L, 0, static_cast<int>(class_table.size()));
                }
                else
                {
                    lua_newtable(L);
                }
                lua_pushvalue(L, -1);
                lua_setglobal(L, class_path[i].c_str());
            }
        }
        else
        {
            lua_getfield(L, -1, class_path[i].c_str());
            if (lua_isnil(L, -1))
            {
                lua_pop(L, 1);

                if (i == (class_path.size() - 1))
                {
                    lua_createtable(L, 0, static_cast<int>(class_table.size()));
                }
                else
                {
                    lua_newtable(L);
                }
                lua_pushvalue(L, -1);
                lua_setfield(L, -3, class_path[i].c_str());
                lua_remove(L, -2);
            }
        }
    }

    luaL_newmetatable(L, class_name.c_str());
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");

    {
        size_t nrecs = static_cast<size_t>(std::count_if(meta_table.cbegin(),
            meta_table.cend(),
            [](const auto& v)
            {
                return v.func.typeOf() == LUA_TFUNCTION;
            }));
        if (nrecs)
        {
            std::vector<luaL_Reg> regs;
            regs.reserve(nrecs + 1);
            for (const auto& v : meta_table)
            {
                if (v.func.typeOf() == LUA_TFUNCTION)
                {
                    regs.push_back({ v.name.c_str(), v.func.func() });
                }
            }
            regs.push_back({ nullptr, nullptr });
            luaL_setfuncs(L, regs.data(), 0);
        }
    }
    lua_pop(L, 1);

    {
        size_t nrecs = static_cast<size_t>(std::count_if(class_table.cbegin(),
            class_table.cend(),
            [](const auto& v)
            {
                return v.func.typeOf() == LUA_TFUNCTION;
            }));
        if (nrecs)
        {
            std::vector<luaL_Reg> regs;
            regs.reserve(nrecs + 1);
            for (const auto& v : class_table)
            {
                if (v.func.typeOf() == LUA_TFUNCTION)
                {
                    regs.push_back({ v.name.c_str(), v.func.func() });
                }
            }
            regs.push_back({ nullptr, nullptr });
            luaL_setfuncs(L, regs.data(), 0);
        }
        for (const auto& v : class_table)
        {
            if (v.func.typeOf() == LUA_TLIGHTUSERDATA)
            {
                lua_pushlightuserdata(L, v.func.lightuserdata());
                lua_setfield(L, -2, v.name.c_str());
            }
        }
    }

    // remove last component of the class path from stack
    lua_pop(L, 1);
}

// get access to the interpreter instance
Interpreter* Interpreter::lua_to_interpreter(lua_State* l)
{
    lua_getglobal(l, "SOMI_INTERPRETER");
    Interpreter* i = reinterpret_cast<Interpreter*>(lua_touserdata(l, -1));
    lua_pop(l, 1);

    return i;
}

// get access to the interpreter machine state
Context* Interpreter::lua_to_context(lua_State* l)
{
    lua_getglobal(l, "SOMI_INTERSTATE");
    Context* s = reinterpret_cast<Context*>(lua_touserdata(l, -1));
    lua_pop(l, 1);

    return s;
}


void Interpreter::addModule(const Module& m)
{
    for (const auto& n : m.names())
    {
        register_class(m_vm, n, m.class_methods(), m.meta_methods());

        /// ideally we should get rid of global names like 'memcache'
        /// and use NS. namespace
        /// todo: add option to enable/disable "simple global somi identifiers"
        for (const auto& gm : m.glob_methods())
        {
            lua_register(m_vm, gm.name.c_str(), gm.func.func());
        }
        m_modules[n] = &m;
    }

    m.onRegister(vm());
}

const Module* Interpreter::getModule(std::string class_name) const
{
    auto it = m_modules.find(class_name);

    return it == m_modules.end() ? nullptr : it->second;
}

std::string Interpreter::take_error(int status, const std::string& def_msg) const
{
    std::string msg;

    if (status && !lua_isnil(vm(), -1))
    {
        const char* smsg = lua_tostring(vm(), -1);
        if (smsg)
            msg = smsg;
        else
            msg = def_msg;
        lua_pop(vm(), 1);
    }
    return msg;
}

OFCondition Interpreter::execute(Context& state)
{
    // load all required variables from incoming State to lua heap
    // may be better use args[] ?
    // .....
    //

    int narg = 0;
    int base = lua_gettop(m_vm) - narg; /* function index */
    lua_pushcfunction(m_vm, traceback); /* push traceback function */
    lua_insert(m_vm, base);             /* put it under chunk and args */

    /* save pointer to interpreter */
    lua_pushlightuserdata(m_vm, this);
    lua_setglobal(m_vm, "SOMI_INTERPRETER");

    /* save pointer to state */
    lua_pushlightuserdata(m_vm, &state);
    lua_setglobal(m_vm, "SOMI_INTERSTATE");

    const int sp0 = lua_gettop(m_vm);
    int status = lua_pcall(m_vm, narg, LUA_MULTRET, base);
    const int sp1 = lua_gettop(m_vm);
    lua_remove(m_vm, base); /* remove traceback function */

    if (status != 0)
    {
        return makeOFCondition(OFM_somiscript, EScriptCond_ExecFailed, OF_error, take_error(status, "Execution error").c_str());
    }

    // unload all required variables from the lua heap back to State

    /* lua returned results handling (via stack)*/
    {
        /* Number of RETURNED results
         * lua_pcall removes the name of called function and its arguments from lua stack
         */
        const int n_returns = sp1 - sp0 + 1 + narg;
        const int sp = lua_gettop(m_vm);
        for (int i = 0; i < n_returns; i++)
        {
            int idx = sp - i;
            std::string output;
            switch (lua_type(m_vm, idx))
            {
                case LUA_TSTRING:
                    output = lua_tostring(m_vm, idx);
                    break;
                case LUA_TNUMBER:
                    output = std::to_string(lua_tonumber(m_vm, idx));
                    break;
                case LUA_TBOOLEAN:
                    output = lua_toboolean(m_vm, idx) ? "true" : "false";
                    break;
                case LUA_TNIL:
                    output = "nil";
                    break;
                default:
                    output = "unknown";  // maybe empty string?
                    break;
            }
            state.data().insert(std::move(output), "stack", -1);
        }

        if (n_returns > 0)
        {
            lua_pop(m_vm, n_returns);
        }
    }

    return EC_Normal;
}

OFCondition Interpreter::loadFile(std::string filepath) const
{
    int status = luaL_loadfile(vm(), filepath.c_str());

    switch (status)
    {
        case 0:
            return EC_Normal;
        case LUA_ERRSYNTAX:
        {
            return makeOFCondition(
                OFM_somiscript, EScriptCond_SyntaxError, OF_error, take_error(status, "Syntax error").c_str());
        }
        case LUA_ERRMEM:
            return EC_MemoryExhausted;
        case LUA_ERRFILE:
            return makeOFCondition(OFM_somiscript, EScriptCond_LoadFileFailed, OF_error, "Failed to load script file");
        default:
            return EC_IllegalParameter;
    }
}

OFCondition Interpreter::loadStream(std::istream& stream, std::string name) const
{
    std::string s;
    char buffer[4096];

    while (stream)
    {
        stream.read(buffer, sizeof(buffer));

        auto read_len = stream.gcount();
        if (read_len > 0)
            s.append(buffer, static_cast<size_t>(read_len));
        else
            break;
    }

    return loadString(s, name);
}

OFCondition Interpreter::loadString(const std::string& script, std::string name) const
{
    int status = luaL_loadbuffer(vm(), script.c_str(), script.length(), name.c_str());

    switch (status)
    {
        case 0:
            return EC_Normal;
        case LUA_ERRSYNTAX:
        {
            return makeOFCondition(
                OFM_somiscript, EScriptCond_SyntaxError, OF_error, take_error(status, "Syntax error").c_str());
        }
        case LUA_ERRMEM:
            return EC_MemoryExhausted;
        case LUA_ERRFILE:
            return makeOFCondition(
                OFM_somiscript, EScriptCond_LoadFileFailed, OF_error, ("Failed to load script '" + name + "'").c_str());
        default:
            return EC_IllegalParameter;
    }
}

// lua function byte code dumping callback
// ud is pointing to std::string variable
static int scriptMemoryWriter([[maybe_unused]] lua_State* ls, const void* p, size_t sz, void* ud)
{
    std::string* sud = reinterpret_cast<std::string*>(ud);
    if (sud && sz && p)
    {
        sud->append(reinterpret_cast<const char*>(p), sz);
    }
    else
        return 1;

    return 0;
}

OFCondition Interpreter::dumpScript(std::string& chunk)
{
#if LUA_VERSION_NUM > 501
    int rc = lua_dump(m_vm, scriptMemoryWriter, &chunk, 0);
#else
    rc = lua_dump(m_vm, scriptMemoryWriter, &chunk);
#endif
    if (rc)
    {
        return makeOFCondition(
            OFM_somiscript, EScriptCond_LoadFileFailed, OF_error, ("lua_dump returned " + std::to_string(rc)).c_str());
    }

    return EC_Normal;
}

lua_State* Interpreter::openState()
{
    lua_State* state = nullptr;

#if LUA_VERSION_NUM < 502
    state = reinterpret_cast<void*>(lua_open());
#else
    state = luaL_newstate();
#endif
    if (state)
        luaL_openlibs(state);

    return state;
}

void Interpreter::closeState(lua_State* state)
{
    if (state)
        lua_close(state);
}

void Interpreter::scriptLogMessage(enum_somiLogLevel level, std::string_view msg)
{
    if (logger())
    {
        const char* fileName = NULL;
        int lineNo = 0;
        logger()->extLOG(level, fileName, lineNo, msg);
    }

    if (m_stdout_enabled)
    {
        m_stdout.push_back(msg.data(), msg.length());
        m_stdout.push_back("\n", strlen("\n"));
    }
}

}
}
//

static int traceback(lua_State* L)
{
    if (!lua_isstring(L, 1)) /* 'message' not a string? */
        return 1;            /* keep it intact */
    lua_getglobal(L, "debug");
    if (!lua_istable(L, -1))
    {
        lua_pop(L, 1);
        return 1;
    }
    lua_getfield(L, -1, "traceback");
    if (!lua_isfunction(L, -1))
    {
        lua_pop(L, 2);
        return 1;
    }
    lua_pushvalue(L, 1);   /* pass error message */
    lua_pushinteger(L, 2); /* skip this function and traceback */
    lua_call(L, 2, 1);     /* call debug.traceback */
    return 1;
}
