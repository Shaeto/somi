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
#include <somi/data/sequence.h>
#include <somi/utils/utils.h>
#include <somi/scripting/context.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/scripting/module.h>
#include <vector>

#include "lua_mod_sequence.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int Sequence_new(lua_State* L);
static int Sequence_get(lua_State* L);
static int Sequence_put(lua_State* L);
static int Sequence_remove(lua_State* L);
static int Sequence_remove_named(lua_State* L);
static int Sequence_exists(lua_State* L);
static int Sequence_gc(lua_State* L);
static int Sequence_tostring(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleSequence::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Sequence";

ModuleSequence::ModuleSequence()
{
    m_meta_methods = { { "__gc", Sequence_gc },
        { "__tostring", Sequence_tostring },
        { "get", Sequence_get },
        { "put", Sequence_put },
        { "remove", Sequence_remove } };

    m_class_methods = { { "new", Sequence_new }, { "remove", Sequence_remove_named }, { "exists", Sequence_exists } };
}

std::vector<std::string> ModuleSequence::names() const
{
    // todo: remove "Sequence" ?

    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Sequence", "Sequence" };
}

}
}

class SomiSequenceAccess
{
public:
    SomiSequenceAccess(somi::data::AutoSequences* sequences,
        const std::string& name,
        size_t numdigits,
        int64_t value = 0,
        int64_t start = 0,
        int64_t end = 0x7FFFFFFF,
        int64_t step = 1)
    : sequences_(sequences)
    , name_{ name }
    , numdigits_{ (numdigits > 16) ? 4 : numdigits }
    {
        sequences_->init(false, name, value, start, end, step);
    }

    int64_t get()
    {
        return sequences_->getValue(name_);
    }

    std::string tostring(size_t numdigits = 0)
    {
        std::string res = i64to_sstr(get());

        if (!numdigits)
            numdigits = numdigits_;

        if (res.length() < numdigits)
            res.insert(0, numdigits - res.length(), '0');

        return res;
    }

    void set(int64_t value)
    {
        sequences_->setValue(name_, value < 0 ? 0 : value);
    }

    void remove()
    {
        sequences_->remove(name_);
    }

    void remove(const char* name)
    {
        sequences_->remove(name ? name : "");
    }

    bool exists(const char* name) const
    {
        return sequences_->exists(name ? name : "");
    }

    somi::data::AutoSequences* sequences_;
    std::string const name_;
    size_t const numdigits_ = 4;
};

static inline SomiSequenceAccess* checkSequence(lua_State* L, int index)
{
    return static_cast<SomiSequenceAccess*>(luaL_checkudata(L, index, somi::lua::ModuleSequence::CLASS_TYPE));
}

static inline SomiSequenceAccess* toSequence(lua_State* L, int index)
{
    return static_cast<SomiSequenceAccess*>(luaL_testudata(L, index, somi::lua::ModuleSequence::CLASS_TYPE));
}

/**
 * @brief NS.Sequence.new(keyname, [length], [start], [value], [end], [step])
 * @param keyname  - mandatory parameter, name of the sequence
 * @param [length] - length of sequence. How many digits in the sequence number. Maximum 16 digits allowed
 * @param [start]  - initial/start number in the sequence
 * @param [value]  - next start number of the sequence when [end] value reached. Must be less than [step]
 * @param [end]    - max value of sequence. When reached, set [value] number
 * @param [step]   - incrementer. By default = 1
 * @return Sequence object
 *
 * Function to create the sequence. Max value for sequence is 2^31 or 2147483648.
 * Records are saved in /var/lib/somi/sequence1 file
 */
static int Sequence_new(lua_State* L)
{
    int argc = lua_gettop(L);

    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    if (!state->sequences)
    {
        return luaL_error(L, "sequence manager is not available");
    }

    if (argc > 6)
    {
        return luaL_error(L, "wrong number of arguments %d", argc);
    }

    lua_Integer numdigits = 0, value = 0, start = 0, end = 0x7FFFFFFF, step = 1;

    std::string name = luaL_checkstdstring(L, 1);

    if (argc > 1)
    {
        numdigits = luaL_checkinteger(L, 2);
    }

    if (argc > 2)
    {
        value = luaL_checkinteger(L, 3);
    }

    if (argc > 3)
    {
        start = luaL_checkinteger(L, 4);
    }

    if (argc > 4)
    {
        end = luaL_checkinteger(L, 5);
    }

    if (argc > 5)
    {
        step = luaL_checkinteger(L, 6);
    }

    SomiSequenceAccess** p = reinterpret_cast<SomiSequenceAccess**>(lua_newuserdata(L, sizeof(SomiSequenceAccess)));
    *p = new SomiSequenceAccess(state->sequences, name, static_cast<size_t>(numdigits), value, start, end, step);

    luaL_getmetatable(L, somi::lua::ModuleSequence::CLASS_TYPE);
    lua_setmetatable(L, -2);

    return 1;
}

/**
 * @brief NS.Sequence:get([length])
 * @param length  - length of output
 *
 * Read and increment a sequence number. Default length of the output equals to number length.
 * If keyname is specified then the output will follow the defined length of the sequence number
 * from NS.Sequence.new function. If length is defined, then the output will have the specified
 * number of digits. The Maximum number of digits is 16. If more than 16 is set, then 4 digits will
 * be used for printing the output.
 */
static int Sequence_get(lua_State* L)
{
    SomiSequenceAccess* seq = checkSequence(L, 1);

    int argc = lua_gettop(L);

    switch (argc)
    {
        case 1:
            lua_pushinteger(L, seq->get());
            break;
        case 2:
        {
            lua_Integer numdigits = luaL_checkinteger(L, 2);
            if (numdigits < 0)
                return luaL_error(L, "wrong argument number of digits");
            lua_pushstdstring(L, seq->tostring(static_cast<size_t>(numdigits)));
        }
        break;
        default:
            return luaL_error(L, "wrong number of arguments");
    }

    return 1;
}

/**
 * @brief NS.Sequence:put(number)
 * @param number  - mandatory parameter, starting value to set
 *
 * Set a specific value to sequence as the starting point
 */
static int Sequence_put(lua_State* L)
{
    SomiSequenceAccess* seq = checkSequence(L, 1);
    lua_Integer val = luaL_checkinteger(L, 2);
    seq->set(val);
    return 0;
}

static int Sequence_tostring(lua_State* L)
{
    SomiSequenceAccess* seq = checkSequence(L, 1);
    lua_pushstdstring(L, seq->tostring());
    return 1;
}

/**
 * @brief NS.Sequence:remove()
 *
 * Remove the sequence, stop incrementing
 */
static int Sequence_remove(lua_State* L)
{
    SomiSequenceAccess* seq = checkSequence(L, 1);
    seq->remove();
    return 0;
}

/**
 * @brief NS.Sequence.remove(keyname)
 * @param keyname  - mandatory parameter, name of the sequence
 *
 * This function to remove the particular sequence from the DB.
 */
static int Sequence_remove_named(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    if (!state->sequences)
    {
        return luaL_error(L, "sequence manager is not available");
    }

    const char* path = luaL_checkstring(L, 1);
    state->sequences->remove(path);
    return 0;
}

/**
 * @brief NS.Sequence.exists(keyname)
 * @param keyname  - mandatory parameter, name of the sequence
 * @return true or false
 *
 * This function to check if the sequence with keyname was created earlier.
 */
static int Sequence_exists(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    if (!state->sequences)
    {
        return luaL_error(L, "sequence manager is not available");
    }

    const char* path = luaL_checkstring(L, 1);
    lua_pushboolean(L, state->sequences->exists(path) ? 1 : 0);
    return 1;
}

static int Sequence_gc(lua_State* L)
{
    auto seq = toSequence(L, 1);
    if (seq)
        seq->~SomiSequenceAccess();
    return 0;
}
