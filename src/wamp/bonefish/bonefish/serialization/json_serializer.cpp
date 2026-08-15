/**
 *  Copyright (C) 2015 Topology LP
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 */

#include <bonefish/serialization/json_serializer.hpp>

#include <bonefish/messages/wamp_message.hpp>
#include <bonefish/messages/wamp_message_factory.hpp>
#include <bonefish/serialization/expandable_buffer_stream.hpp>
#include <iostream>
#include <msgpack.hpp>
#include <json/serializer.h>
#include <json/msgpack.h>
#include <somi/utils/decode.h>
#include <somi/utils/encode.h>
#include <sstream>
#include <stdexcept>

namespace bonefish
{

wamp_message* json_serializer::deserialize(const char* buffer, size_t length) const
{
    msgpack::zone zone;
    msgpack::object item(Json::from_string(std::string_view(buffer, length)), zone);

    std::vector<msgpack::object> fields;
    item.convert(fields);

    wamp_message_type type = static_cast<wamp_message_type>(fields[0].as<unsigned>());
    std::unique_ptr<wamp_message> message(wamp_message_factory::create_message(type));
    if (message)
    {
        message->unmarshal(fields, std::move(zone));
    }
    else
    {
        throw std::runtime_error("no deserializer defined for message");
    }

    return message.release();
}

expandable_buffer json_serializer::serialize(const wamp_message& message) const
{
    const std::vector<msgpack::object>& fields = message.marshal();

    Json::Value root = Json::arrayValue;
    for (const msgpack::object& field : fields)
    {
        root.append(std::move(field.as<Json::Value>()));
    }

    expandable_buffer buffer(10 * 1024);
    expandable_buffer_ostream ebs(buffer);
    Json::to_stream(ebs, root);
    return buffer;
}

}  // namespace bonefish
