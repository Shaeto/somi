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
                static_cast<int>(flags),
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
