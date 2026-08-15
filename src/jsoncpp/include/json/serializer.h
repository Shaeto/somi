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

inline std::ostream& to_stream(std::ostream& sout, const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["emitUTF8"] = true;
    builder["indentation"] = "";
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
