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

#include <somi/tests/test.h>
#include <somi/utils/decode.h>
#include <bonefish/serialization/wamp_serializers.hpp>
#include <bonefish/serialization/msgpack_serializer.hpp>
#include <bonefish/serialization/json_serializer.hpp>
#include <bonefish/messages/wamp_message.hpp>
#include <bonefish/messages/wamp_hello_message.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "bonefish/serialization/expandable_buffer.hpp"
#include "bonefish/serialization/wamp_serializer.hpp"
#include "bonefish/serialization/wamp_serializer_type.hpp"

class OFLogger;

extern OFLogger testLogger;

NSTEST(JSON_MESSAGE_SERIALIZER)
{
    using namespace std::string_literals;

    std::string_view json
        = "[1,\"somi\",{\"agent\":\"Wampy.js v8.0.1\",\"roles\":{\"publisher\":{\"features\":{\"subscriber_blackwhite_listing\":true,\"publisher_exclusion\":true,\"publisher_identification\":true,\"payload_passthru_mode\":true}},\"subscriber\":{\"features\":{\"pattern_based_subscription\":true,\"publication_trustlevels\":true,\"publisher_identification\":true,\"payload_passthru_mode\":true}},\"caller\":{\"features\":{\"caller_identification\":true,\"progressive_call_results\":true,\"call_canceling\":true,\"call_timeout\":true,\"payload_passthru_mode\":true}},\"callee\":{\"features\":{\"caller_identification\":true,\"call_trustlevels\":true,\"pattern_based_registration\":true,\"shared_registration\":true,\"payload_passthru_mode\":true}}}}]";

    std::shared_ptr<bonefish::wamp_serializers> serializers = std::make_shared<bonefish::wamp_serializers>();
    serializers->add_serializer(std::make_shared<bonefish::json_serializer>());

    std::shared_ptr<bonefish::wamp_serializer> serializer = serializers->get_serializer(bonefish::wamp_serializer_type::JSON);
    NSCHECK(serializer != nullptr);

    std::unique_ptr<bonefish::wamp_message> message(serializer->deserialize(json.data(), json.length()));
    NSCHECK(message != nullptr);

    bonefish::wamp_hello_message* hello_message = static_cast<bonefish::wamp_hello_message*>(message.get());
    NSCHECK(hello_message);
    NSCHECK(hello_message->get_realm() == "somi");

    auto buffer = serializer->serialize(*hello_message);
    NSCHECK(buffer.size());
    // NSDIAG((std::string_view{ buffer.data(), buffer.size() }));

    return 0;
}

NSTEST(MSGPACK_MESSAGE_SERIALIZER)
{
    std::string_view msgpack_b64
        = "kwGkc29taYKlYWdlbnSvV2FtcHkuanMgdjguMC4xpXJvbGVzhKlwdWJsaXNoZXKBqGZlYXR1cmVzhL1zdWJzY3JpYmVyX2JsYWNrd2hpdGVfbGlzdGluZ8OzcHVibGlzaGVyX2V4Y2x1c2lvbsO4cHVibGlzaGVyX2lkZW50aWZpY2F0aW9uw7VwYXlsb2FkX3Bhc3N0aHJ1X21vZGXDqnN1YnNjcmliZXKBqGZlYXR1cmVzhLpwYXR0ZXJuX2Jhc2VkX3N1YnNjcmlwdGlvbsO3cHVibGljYXRpb25fdHJ1c3RsZXZlbHPDuHB1Ymxpc2hlcl9pZGVudGlmaWNhdGlvbsO1cGF5bG9hZF9wYXNzdGhydV9tb2Rlw6ZjYWxsZXKBqGZlYXR1cmVzhbVjYWxsZXJfaWRlbnRpZmljYXRpb27DuHByb2dyZXNzaXZlX2NhbGxfcmVzdWx0c8OuY2FsbF9jYW5jZWxpbmfDrGNhbGxfdGltZW91dMO1cGF5bG9hZF9wYXNzdGhydV9tb2Rlw6ZjYWxsZWWBqGZlYXR1cmVzhbVjYWxsZXJfaWRlbnRpZmljYXRpb27DsGNhbGxfdHJ1c3RsZXZlbHPDunBhdHRlcm5fYmFzZWRfcmVnaXN0cmF0aW9uw7NzaGFyZWRfcmVnaXN0cmF0aW9uw7VwYXlsb2FkX3Bhc3N0aHJ1X21vZGXD";

    std::shared_ptr<bonefish::wamp_serializers> serializers = std::make_shared<bonefish::wamp_serializers>();
    serializers->add_serializer(std::make_shared<bonefish::msgpack_serializer>());

    std::shared_ptr<bonefish::wamp_serializer> serializer = serializers->get_serializer(bonefish::wamp_serializer_type::MSGPACK);
    NSCHECK(serializer != nullptr);

    std::string msgpack = Base64Decode(msgpack_b64);
    std::unique_ptr<bonefish::wamp_message> message(serializer->deserialize(msgpack.c_str(), msgpack.length()));
    NSCHECK(message != nullptr);

    bonefish::wamp_hello_message* hello_message = static_cast<bonefish::wamp_hello_message*>(message.get());
    NSCHECK(hello_message);
    NSCHECK(hello_message->get_realm() == "somi");

    auto buffer = serializer->serialize(*hello_message);
    NSCHECK(buffer.size());
    // NSDIAG((std::string_view{buffer.data(), buffer.size()}));

    return 0;
}
