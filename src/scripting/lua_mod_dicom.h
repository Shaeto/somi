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
