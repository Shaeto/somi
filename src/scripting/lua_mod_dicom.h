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

#ifndef NSSOMI_LUA_MODULE_DICOM_H
#define NSSOMI_LUA_MODULE_DICOM_H

#include <somi/dataobj.h>
#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <string>

#include "lua.h"

namespace somi
{

namespace lua
{

class DicomContainer
{
public:
    DicomContainer(somi::data::object* obj, bool free_obj)
    {
        m_cobject = nullptr;
        m_object = obj;
        m_free_obj = free_obj;
    }

    DicomContainer(const somi::data::object* obj, bool free_obj)
    {
        m_cobject = obj;
        m_object = nullptr;
        m_free_obj = free_obj;
    }

    DicomContainer(const DicomContainer&) = delete;

    DicomContainer(DicomContainer&&) = delete;

    DicomContainer& operator=(const DicomContainer&) = delete;

    virtual ~DicomContainer()
    {
        if (m_free_obj)
        {
            if (m_object)
            {
                delete m_object;
            }
            else if (m_cobject)
            {
                delete m_cobject;
            }
        }
    }

    somi::data::object* object() const
    {
        return m_object;
    }

    const somi::data::object* cobject() const
    {
        return m_object ? m_object : m_cobject;
    }

protected:
private:
    const somi::data::object* m_cobject;
    somi::data::object* m_object;
    bool m_free_obj;
};

class ModuleDicom : public Module
{
public:
    ModuleDicom();

    std::vector<std::string> names() const override;

    static bool is_dicom_object(lua_State* state, int index);
    static somi::lua::DicomContainer* get_object(lua_State* state, int index);
    static void put_object(lua_State* state, somi::lua::DicomContainer* p);

public:
    static const char* CLASS_TYPE;
};

}
}
#endif
