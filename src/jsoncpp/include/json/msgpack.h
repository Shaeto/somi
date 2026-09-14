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

#ifndef JSON_MSGPACK_H_INCLUDED
#define JSON_MSGPACK_H_INCLUDED

#include <json/value.h>
#include <msgpack.hpp>

// конверторы Json::Value в MSGPACK и обратно

// пространство имен для адаптеров msgpack
namespace msgpack
{
MSGPACK_API_VERSION_NAMESPACE(MSGPACK_DEFAULT_API_NS)
{
    namespace adaptor
    {

    // Конвертер из msgpack::object в Json::Value (распаковка)
    template<>
    struct convert<Json::Value>
    {
        msgpack::object const& operator()(msgpack::object const& o, Json::Value& v) const
        {
            switch (o.type)
            {
                case msgpack::type::BOOLEAN:
                    v = Json::Value(o.via.boolean);
                    break;
                case msgpack::type::POSITIVE_INTEGER:
                    v = Json::Value(o.via.u64);
                    break;
                case msgpack::type::NEGATIVE_INTEGER:
                    v = Json::Value(o.via.i64);
                    break;
                case msgpack::type::FLOAT:
                    v = Json::Value(o.via.f64);
                    break;
                case msgpack::type::STR:
                    v = Json::Value(o.via.str.ptr, o.via.str.ptr + o.via.str.size);
                    break;
                case msgpack::type::BIN:
                    v = Json::Value(
                        static_cast<const char*>(o.via.bin.ptr), static_cast<const char*>(o.via.bin.ptr) + o.via.bin.size);
                    break;
                case msgpack::type::ARRAY:
                {
                    v = Json::arrayValue;
                    msgpack::object* ptr = o.via.array.ptr;
                    const msgpack::object* end = ptr + o.via.array.size;
                    for (; ptr < end; ++ptr)
                    {
                        v.append(ptr->as<Json::Value>());
                    }
                }
                break;
                case msgpack::type::MAP:
                {
                    v = Json::objectValue;
                    msgpack::object_kv* ptr = o.via.map.ptr;
                    const msgpack::object_kv* end = ptr + o.via.map.size;
                    for (; ptr < end; ++ptr)
                    {
                        std::string key;
                        switch (ptr->key.type)
                        {
                            case msgpack::type::BOOLEAN:
                                key = std::to_string(ptr->key.via.boolean);
                                break;
                            case msgpack::type::POSITIVE_INTEGER:
                                key = std::to_string(ptr->key.via.u64);
                                break;
                            case msgpack::type::NEGATIVE_INTEGER:
                                key = std::to_string(ptr->key.via.i64);
                                break;
                            case msgpack::type::FLOAT:
                                key = std::to_string(ptr->key.via.f64);
                                break;
                            case msgpack::type::STR:
                                key.assign(ptr->key.via.str.ptr, ptr->key.via.str.size);
                                break;
                            case msgpack::type::BIN:
                                key.assign(ptr->key.via.bin.ptr, ptr->key.via.bin.size);
                                break;
                            default:
                                throw msgpack::type_error();
                        }
                        v[key] = ptr->val.as<Json::Value>();
                    }
                }
                break;
                case msgpack::type::NIL:
                    v = Json::nullValue;
                    break;
                default:
                    throw msgpack::type_error();
            }
            return o;
        }
    };

    // Конвертер из Json::Value в msgpack (упаковка)
    template<>
    struct pack<Json::Value>
    {
        template<typename Stream>
        msgpack::packer<Stream>& operator()(msgpack::packer<Stream>& o, Json::Value const& v) const
        {
            switch (v.type())
            {
                case Json::nullValue:
                    o.pack_nil();
                    break;
                case Json::intValue:
                    o.pack(v.asLargestInt());
                    break;
                case Json::uintValue:
                    o.pack(v.asLargestInt());
                    break;
                case Json::realValue:
                    o.pack(v.asDouble());
                    break;
                case Json::stringValue:
                {
                    char const* str;
                    char const* end;
                    bool ok = v.getString(&str, &end);
                    if (!ok)
                        throw msgpack::type_error();
                    uint32_t size = checked_get_container_size(static_cast<size_t>(end - str));
                    o.pack_str(size);
                    o.pack_str_body(str, size);
                }
                break;
                case Json::booleanValue:
                    o.pack(v.asBool());
                    break;
                case Json::arrayValue:
                {
                    Json::ArrayIndex size = v.size();
                    o.pack_array(size);
                    for (Json::ArrayIndex index = 0; index < size; ++index)
                    {
                        o.pack(v[index]);
                    }
                }
                break;
                case Json::objectValue:
                {
                    Json::Value::Members members(v.getMemberNames());
                    o.pack_map(members.size());
                    for (auto it = members.begin(); it != members.end(); ++it)
                    {
                        const Json::String& name = *it;
                        o.pack(name);
                        o.pack(v[name]);
                    }
                }
                break;
                default:
                    throw msgpack::type_error();
            }
            return o;
        }
    };

    template<>
    struct object_with_zone<Json::Value>
    {
        void operator()(msgpack::object::with_zone& o, Json::Value const& v) const
        {
            switch (v.type())
            {
                case Json::nullValue:
                    o.type = msgpack::type::NIL;
                    break;
                case Json::intValue:
                {
                    auto i64 = v.asLargestInt();
                    if (i64 >= 0)
                    {
                        o.type = msgpack::type::POSITIVE_INTEGER;
                        o.via.u64 = static_cast<uint64_t>(i64);
                    }
                    else
                    {
                        o.type = msgpack::type::NEGATIVE_INTEGER;
                        o.via.i64 = i64;
                    }
                }
                break;
                case Json::uintValue:
                    o.type = msgpack::type::POSITIVE_INTEGER;
                    o.via.u64 = static_cast<uint64_t>(v.asLargestInt());
                    break;
                case Json::realValue:
                    o.type = msgpack::type::FLOAT;
                    o.via.f64 = v.asDouble();
                    break;
                case Json::stringValue:
                {
                    char const* str;
                    char const* end;
                    bool ok = v.getString(&str, &end);
                    if (!ok)
                        throw msgpack::type_error();

                    o.type = msgpack::type::STR;
                    uint32_t size = checked_get_container_size(static_cast<size_t>(end - str));
                    char* ptr = static_cast<char*>(o.zone.allocate_align(size, MSGPACK_ZONE_ALIGNOF(char)));
                    o.via.str.ptr = ptr;
                    o.via.str.size = size;
                    std::memcpy(ptr, str, static_cast<size_t>(end - str));
                }
                break;
                case Json::booleanValue:
                    o.type = msgpack::type::BOOLEAN;
                    o.via.boolean = v.asBool();
                    break;
                case Json::arrayValue:
                {
                    Json::ArrayIndex size = v.size();
                    o.type = msgpack::type::ARRAY;
                    o.via.array.size = size;
                    o.via.array.ptr = static_cast<msgpack::object*>(o.zone.allocate_align(
                        sizeof(msgpack::object) * o.via.array.size, MSGPACK_ZONE_ALIGNOF(msgpack::object)));

                    for (Json::ArrayIndex index = 0; index < size; ++index)
                    {
                        o.via.array.ptr[index] = msgpack::object(v[index], o.zone);
                    }
                }
                break;
                case Json::objectValue:
                {
                    Json::Value::Members members(v.getMemberNames());
                    o.type = msgpack::type::MAP;
                    o.via.map.size = static_cast<uint32_t>(members.size());
                    o.via.map.ptr = static_cast<msgpack::object_kv*>(o.zone.allocate_align(
                        sizeof(msgpack::object_kv) * o.via.map.size, MSGPACK_ZONE_ALIGNOF(msgpack::object_kv)));
                    size_t index = 0;
                    for (auto it = members.begin(); it != members.end(); ++it, ++index)
                    {
                        const Json::String& name = *it;
                        o.via.map.ptr[index].key = msgpack::object(name, o.zone);
                        o.via.map.ptr[index].val = msgpack::object(v[name], o.zone);
                    }
                }
                break;
                default:
                    throw msgpack::type_error();
            }
        }
    };

    }  // namespace adaptor
}  // MSGPACK_API_VERSION_NAMESPACE(MSGPACK_DEFAULT_API_NS)
}  // namespace msgpack

#endif  /// JSON_MSGPACK_H_INCLUDED