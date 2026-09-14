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

#ifndef NSSOMI_REPR_BASE_H
#define NSSOMI_REPR_BASE_H

#include <dcmtk/ofstd/ofcond.h>

#include <unordered_map>
#include <memory>

namespace somi
{
namespace repr
{

class Parameter
{
public:
    Parameter() : m_type(ParameterType::Undef)
    {
        m_value.s = nullptr;
    }

    Parameter(int v) : m_type(ParameterType::Int)
    {
        m_value.i = v;
    }

    Parameter(float v) : m_type(ParameterType::Float)
    {
        m_value.f = v;
    }

    Parameter(std::string v) : m_type(ParameterType::String)
    {
        m_value.s = new std::string(v);
    }

    Parameter(const char* v)
    {
        if (v)
        {
            m_type = ParameterType::String;
            m_value.s = new std::string(v);
        }
        else
        {
            m_type = ParameterType::Undef;
        }
    }

    Parameter(const Parameter& that)
    {
        switch (that.m_type)
        {
            case ParameterType::Undef:
                break;
            case ParameterType::Int:
                m_value.i = that.m_value.i;
                break;
            case ParameterType::Float:
                m_value.f = that.m_value.f;
                break;
            case ParameterType::String:
                m_value.s = new std::string(*that.m_value.s);
                break;
        }
        m_type = that.m_type;
    }

    Parameter(Parameter&& that) noexcept
    {
        switch (that.m_type)
        {
            case ParameterType::Undef:
                break;
            case ParameterType::Int:
                m_value.i = that.m_value.i;
                break;
            case ParameterType::Float:
                m_value.f = that.m_value.f;
                break;
            case ParameterType::String:
                std::swap(m_value.s, that.m_value.s);
                break;
        }
        m_type = that.m_type;
        that.m_type = ParameterType::Undef;
    }

    Parameter& operator=(const Parameter& that)
    {
        if (this != &that)
        {
            switch (that.m_type)
            {
                case ParameterType::Undef:
                    break;
                case ParameterType::Int:
                    m_value.i = that.m_value.i;
                    break;
                case ParameterType::Float:
                    m_value.f = that.m_value.f;
                    break;
                case ParameterType::String:
                    m_value.s = new std::string(*that.m_value.s);
                    break;
            }

            m_type = that.m_type;
        }
        return *this;
    }

    virtual ~Parameter()
    {
        if (m_type == ParameterType::String && m_value.s)
            delete m_value.s;
    }

    int getInt() const
    {
        return 0;
    }

    float getFloat() const
    {
        return 0.0;
    }

    std::string getStr() const
    {
        return "";
    }

protected:
    enum class ParameterType
    {
        Undef,
        Int,
        Float,
        String
    };

private:
    ParameterType m_type;
    union
    {
        int i;
        float f;
        std::string* s;
    } m_value;
};

class Parameters
{
public:
    Parameters()
    {
    }
    Parameters(std::unordered_map<std::string, Parameter> params) : m_params(params)
    {
    }
    virtual ~Parameters()
    {
    }

    bool getInt(std::string name, int& value) const
    {
        auto it = m_params.find(name);
        if (it == m_params.end())
            return false;
        try
        {
            value = it->second.getInt();
        }
        catch (const std::exception&)
        {
            return false;
        }
        return true;
    }

    int getIntDef(std::string name, int def = 0) const
    {
        getInt(name, def);
        return def;
    }

    void setInt(std::string name, int value)
    {
        m_params[name] = Parameter(value);
    }

    bool getStr(std::string name, std::string& value) const
    {
        auto it = m_params.find(name);
        if (it == m_params.end())
            return false;

        try
        {
            value = it->second.getStr();
        }
        catch (const std::exception&)
        {
            return false;
        }
        return true;
    }

    std::string getStrDef(std::string name, std::string def = "") const
    {
        getStr(name, def);
        return def;
    }

    void setStr(std::string name, std::string value)
    {
        m_params[name] = Parameter(value);
    }

    bool getFloat(std::string name, float& value) const
    {
        auto it = m_params.find(name);
        if (it == m_params.end())
            return false;

        try
        {
            value = it->second.getFloat();
        }
        catch (const std::exception&)
        {
            return false;
        }
        return true;
    }

    float getFloatDef(std::string name, float def = 0.0) const
    {
        getFloat(name, def);
        return def;
    }

    void setFloat(std::string name, float value)
    {
        m_params[name] = Parameter(value);
    }

protected:
private:
    std::unordered_map<std::string, Parameter> m_params;
};

class Writer
{
public:
    virtual OFCondition write(std::ostream& output) = 0;

    /** write everything to std::string
     * @param output output string to write data
     * @return EC_Normal or error condition
     */
    OFCondition write(std::string& output);

    virtual ~Writer()
    {
    }

    virtual std::unique_ptr<Writer> clone() const = 0;

protected:
private:
};

}
}
#endif
