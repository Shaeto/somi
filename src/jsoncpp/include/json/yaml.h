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

#ifndef JSON_YAML_H_INCLUDED
#define JSON_YAML_H_INCLUDED

#include <json/value.h>

// конверторы Json::Value в YAML

namespace Json
{
namespace yaml
{

namespace
{
// Вспомогательная функция для безопасного форматирования строк в YAML
std::string formatYamlString(std::string_view str)
{
    if (str.empty())
    {
        return "\"\"";
    }

    // Оборачиваем в кавычки, если есть спецсимволы, переносы строк, пробелы по краям
    // или строка похожа на булево значение / null / число
    bool needsQuotes = (str.front() == ' ' || str.back() == ' ')
        || (str.find_first_of(":#{}[],&*!|>'\"%@`\n\r\t") != std::string_view::npos)
        || (str == "true" || str == "false" || str == "null" || str == "~");

    if (!needsQuotes)
    {
        return std::string(str);
    }

    std::string escaped = "\"";
    for (char c : str)
    {
        switch (c)
        {
            case '"':
                escaped += "\\\"";
                break;
            case '\\':
                escaped += "\\\\";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += c;
                break;
        }
    }
    escaped += '"';
    return escaped;
}

void toYamlImpl(const Json::Value& value, std::ostream& out, size_t indent, bool isArrayElement)
{
    const std::string pad(indent, ' ');

    if (value.isObject())
    {
        if (value.empty())
        {
            out << "{}\n";
            return;
        }
        bool first = true;
        for (const auto& key : value.getMemberNames())
        {
            // Если это первый ключ объекта внутри массива, отступ не нужен (он уже есть после "- ")
            if (!first || !isArrayElement)
            {
                out << pad;
            }
            first = false;

            out << formatYamlString(key) << ":";
            const auto& child = value[key];

            if ((child.isObject() && !child.empty()) || (child.isArray() && !child.empty()))
            {
                out << "\n";
                toYamlImpl(child, out, indent + 2, false);
            }
            else
            {
                out << " ";
                toYamlImpl(child, out, indent + 2, false);
            }
        }
    }
    else if (value.isArray())
    {
        if (value.empty())
        {
            out << "[]\n";
            return;
        }
        for (Json::ArrayIndex i = 0; i < value.size(); ++i)
        {
            out << pad << "- ";
            const auto& item = value[i];

            if (item.isArray() && !item.empty())
            {
                out << "\n";
                toYamlImpl(item, out, indent + 2, false);
            }
            else
            {
                toYamlImpl(item, out, indent + 2, true);
            }
        }
    }
    else if (value.isString())
    {
        out << formatYamlString(value.asString()) << "\n";
    }
    else if (value.isBool())
    {
        out << (value.asBool() ? "true\n" : "false\n");
    }
    else if (value.isInt64())
    {
        out << value.asInt64() << "\n";
    }
    else if (value.isUInt64())
    {
        out << value.asUInt64() << "\n";
    }
    else if (value.isDouble())
    {
        out << value.asDouble() << "\n";
    }
    else if (value.isNull())
    {
        out << "null\n";
    }
}

}  // namespace

inline std::ostream& to_stream(std::ostream& out, const Json::Value& value)
{
    toYamlImpl(value, out, 0, false);
    return out;
}

}  // namespace yaml
}  // namespace Json

#endif  /// JSON_YAML_H_INCLUDED