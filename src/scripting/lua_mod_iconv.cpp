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

#include <somi/vendor.h>
#include <dcmtk/ofstd/ofchrenc.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/scripting/module.h>
#include <vector>

#include "lua_mod_iconv.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int dcmiconv(lua_State* L);

namespace somi
{

namespace lua
{

ModuleIconv::ModuleIconv()
{
    m_glob_methods = { { "iconv", dcmiconv } };
}

std::vector<std::string> ModuleIconv::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Charset" };
}

}
}

/// dcmiconv("ASCII", "UTF-8", "Hello World!")
/// dcmiconv("UTF-8", "ASCII", "안녕하세요 월드!", { transliterate = 1, discardIllegal = 1 })

static int dcmiconv(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string from_enc = luaL_checkstdstring(L, 1);
    std::string to_enc = luaL_checkstdstring(L, 2);
    std::string value = luaL_checkstdstring(L, 3);

    unsigned int flags = 0;

    if (argc > 3)
    {
        if (lua_istable(L, 4))
        {
            int field_type_ = lua_getfield(L, 4, "transliterate");
            switch (field_type_)
            {
                case LUA_TNUMBER:
                case LUA_TSTRING:
                    if (lua_tointeger(L, -1))
                        flags |= OFCharacterEncoding::TransliterateIllegalSequences;
                    break;
                case LUA_TBOOLEAN:
                    if (lua_toboolean(L, -1))
                        flags |= OFCharacterEncoding::TransliterateIllegalSequences;
                    break;
            }
            lua_pop(L, 1);

            field_type_ = lua_getfield(L, 4, "discardIllegal");
            switch (field_type_)
            {
                case LUA_TNUMBER:
                case LUA_TSTRING:
                    if (lua_tointeger(L, -1))
                        flags |= OFCharacterEncoding::DiscardIllegalSequences;
                    break;
                case LUA_TBOOLEAN:
                    if (lua_toboolean(L, -1))
                        flags |= OFCharacterEncoding::DiscardIllegalSequences;
                    break;
            }
            lua_pop(L, 1);
        }
    }

    OFCondition cond;
    OFCharacterEncoding enc;

    cond = enc.selectEncoding(from_enc, to_enc);
    if (cond.bad())
    {
        luaL_error(
            L, "failed to initialize '%s'->'%s' character conversion [%s]", from_enc.c_str(), to_enc.c_str(), cond.text());
        return 0;
    }

    if (flags)
    {
        cond = enc.setConversionFlags(flags);
        if (cond.bad())
        {
            luaL_error(L,
                "failed to set conversion flags %d '%s'->'%s' [%s]",
                (int) flags,
                from_enc.c_str(),
                to_enc.c_str(),
                cond.text());
            return 0;
        }
    }

    std::string res;
    cond = enc.convertString(value, res);

    if (cond.bad())
    {
        luaL_error(
            L, "(%s -> %s) iconv failed: in string '%s' [%s]", from_enc.c_str(), to_enc.c_str(), value.c_str(), cond.text());
        return 0;
    }

    lua_pushlstring(L, res.c_str(), res.length());

    return 1;
}
