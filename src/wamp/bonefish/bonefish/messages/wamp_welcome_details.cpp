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

#include <bonefish/messages/wamp_welcome_details.hpp>
#include <stdexcept>

namespace bonefish
{

msgpack::object wamp_welcome_details::marshal(msgpack::zone& zone) const
{
    msgpack::object::with_zone roles(zone);
    roles.type = msgpack::type::MAP;
    roles.via.map.size = m_roles.size();
    roles.via.map.ptr
        = static_cast<msgpack::object_kv*>(roles.zone.allocate_align(sizeof(msgpack::object_kv) * roles.via.map.size));

    unsigned index = 0;
    for (const auto& role : m_roles)
    {
        msgpack::object::with_zone features(roles.zone);
        features.type = msgpack::type::MAP;

        const auto& attributes = role.get_features().get_attributes();
        if (attributes.size() == 0)
        {
            features.via.map.size = 0;
            features.via.map.ptr = nullptr;
        }
        else
        {
            features.via.map.size = 1;
            features.via.map.ptr = static_cast<msgpack::object_kv*>(
                features.zone.allocate_align(sizeof(msgpack::object_kv) * features.via.map.size));
            features.via.map.ptr[0].key = msgpack::object(std::string("features"), features.zone);
            features.via.map.ptr[0].val = msgpack::object(attributes, features.zone);
        }

        const std::string role_name(role_type_to_string(role.get_type()));
        roles.via.map.ptr[index].key = msgpack::object(role_name, roles.zone);
        roles.via.map.ptr[index].val = *(static_cast<msgpack::object*>(&features));
        ++index;
    }

    msgpack::object::with_zone details(zone);
    details.type = msgpack::type::MAP;
    details.via.map.size = 1 + m_extra.size();
    details.via.map.ptr
        = static_cast<msgpack::object_kv*>(details.zone.allocate_align(sizeof(msgpack::object_kv) * details.via.map.size));
    details.via.map.ptr[0].key = msgpack::object(std::string("roles"), details.zone);
    details.via.map.ptr[0].val = *(static_cast<msgpack::object*>(&roles));

    index = 1;
    for (const auto& [extra_key, extra_value] : m_extra)
    {
        details.via.map.ptr[index].key = msgpack::object(extra_key, details.zone);
        details.via.map.ptr[index].val = msgpack::object(extra_value, details.zone);
        ++index;
    }

    return details;
}

void wamp_welcome_details::unmarshal(const msgpack::object& details)
{
    throw std::logic_error("unmarshal not implemented");
}

}  // namespace bonefish
