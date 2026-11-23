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

#ifndef JSON_SERIALIZER_H_INCLUDED
#define JSON_SERIALIZER_H_INCLUDED

#if !defined(JSON_IS_AMALGAMATION)
#include "serializer.h"
#endif  // if !defined(JSON_IS_AMALGAMATION)
#include <string>
#include <string_view>
#include <memory>
#include <json/value.h>
#include <json/reader.h>
#include <json/writer.h>

// набор JSON сериализаторов применяемых для СОМИ

namespace Json
{

inline std::string to_string(const Json::Value& value) noexcept
{
    try
    {
        Json::StreamWriterBuilder builder;
        builder["emitUTF8"] = true;
        builder["indentation"] = "";
        return Json::writeString(builder, value);
    }
    catch (const std::exception& e)
    {
    }
    return "";
}

inline std::ostream& to_stream(std::ostream& sout, const Json::Value& value, std::string_view indentation = "")
{
    Json::StreamWriterBuilder builder;
    builder["emitUTF8"] = true;
    builder["indentation"] = std::string(indentation);
    const std::unique_ptr<StreamWriter> writer(builder.newStreamWriter());
    writer->write(value, &sout);
    return sout;
}

// может выкинуть исключение
inline Json::Value from_string(std::string_view value)
{
    Json::CharReaderBuilder rbuilder;

    std::unique_ptr<Json::CharReader> reader(rbuilder.newCharReader());

    Json::Value root;
    std::string errors;

    const char* start = value.data();
    const char* end = start + value.length();

    bool success = reader->parse(start, end, &root, &errors);
    if (!success)
        throw std::runtime_error(errors);

    return root;
}

}

#endif  // JSON_SERIALIZER_H_INCLUDED
