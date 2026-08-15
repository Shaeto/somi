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

#ifndef BONEFISH_WAMP_AUTH_HPP
#define BONEFISH_WAMP_AUTH_HPP

#include <bonefish/identifiers/wamp_session_id.hpp>
#include <bonefish/messages/wamp_message_type.hpp>

namespace somi
{
namespace auth
{
class provider;
}
}

namespace bonefish
{

class wamp_session;
class wamp_auth_identity;
class wamp_hello_message;
class wamp_authenticate_message;

class wamp_auth
{
public:
    enum class wamp_hello_result : int
    {
        // authentication confirmed and available for check
        CONFIRMED,
        // authentication started, challenge message was sent to client
        CHALLENGE,
        // authentication failed due to a technical runtime failure
        FAILED,
        // authentication rejected due to a logical state (disabled etc)
        REJECTED,
        // client did not provide the required, non-anonymous, authentication information
        REQUIRED,
        // no authentication method the client offered is accepted
        NOMETHOD
    };

    enum class wamp_auth_result : int
    {
        // authentication approved
        APPROVED,
        // authentication denied (e.g. "wrong password")
        DENIED,
        // authentication failed due to a technical runtime failure
        FAILED
    };

public:
    wamp_auth(std::string_view somi_prefix, const std::weak_ptr<somi::auth::provider>& auth_provider);
    ~wamp_auth();

    void attach_session(const std::shared_ptr<wamp_session>& session);
    void detach_session(const wamp_session_id& session_id);

    wamp_hello_result process_hello_message(const wamp_session_id& session_id, wamp_hello_message* hello_message);
    wamp_auth_result process_authenticate_message(
        const wamp_session_id& session_id, wamp_authenticate_message* authenticate_message);

    bool get_identity(
        const wamp_session_id& session_id, std::function<void(const wamp_session_id&, const wamp_auth_identity&)> reader) const;
    bool can_subscribe_topic(const wamp_session_id& session_id, std::string_view topic) const;
    bool can_publish_topic(const wamp_session_id& session_id, std::string_view topic) const;
    bool can_register_procedure(const wamp_session_id& session_id, std::string_view procedure) const;
    bool can_call_procedure(const wamp_session_id& session_id, std::string_view procedure) const;
    void revoke_access(const wamp_session_id& session_id);

private:
    /// префикс с которого начинаются имена WAMP объектов принадлежащих локальному СОМИ
    std::string m_somi_prefix;

    /// Reference to the external authentication provider
    std::weak_ptr<somi::auth::provider> m_auth_provider;

    /// Tracks the sessions that are currently attached to the dealer.
    std::unordered_map<wamp_session_id, std::shared_ptr<wamp_session>> m_sessions;

    /// Tracks the identitys that have been authenticated for each session
    std::unordered_map<wamp_session_id, std::unique_ptr<wamp_auth_identity>> m_session_identity;

    std::string make_wampcra_challenge(const wamp_session_id& session_id,
        std::string_view authid,
        std::string_view authrole,
        std::string_view authmethod,
        std::string_view authprovider) const;
};

}  // namespace bonefish

#endif  // BONEFISH_WAMP_AUTH_HPP
