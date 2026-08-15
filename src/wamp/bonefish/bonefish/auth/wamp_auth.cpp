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

#include <bonefish/auth/wamp_auth.hpp>
#include <bonefish/auth/wamp_auth_identity.hpp>
#include <bonefish/session/wamp_session.hpp>
#include <bonefish/messages/wamp_hello_message.hpp>
#include <bonefish/messages/wamp_hello_details.hpp>
#include <bonefish/messages/wamp_challenge_message.hpp>
#include <bonefish/messages/wamp_challenge_extra.hpp>
#include <bonefish/messages/wamp_authenticate_message.hpp>
#include <bonefish/trace/trace.hpp>
#include <json/writer.h>
#include <somi/auth/provider.h>
#include <somi/auth/urn.h>
#include <somi/utils/utils.h>
#include <somi/crypto/random.h>
#include <somi/utils/decode.h>

#include <cassert>
#include <iostream>
#include <stdexcept>

namespace bonefish
{

wamp_auth::wamp_auth(std::string_view somi_prefix, const std::weak_ptr<somi::auth::provider>& auth_provider)
: m_somi_prefix(somi_prefix)
, m_auth_provider(auth_provider)
, m_sessions()
, m_session_identity()
{
}

wamp_auth::~wamp_auth()
{
}

void wamp_auth::attach_session(const std::shared_ptr<wamp_session>& session)
{
    BONEFISH_TRACE("attach session: %1%", *session);
    auto result = m_sessions.insert(std::make_pair(session->get_session_id(), session));
    if (!result.second)
    {
        throw std::logic_error("auth session already registered");
    }
}

void wamp_auth::detach_session(const wamp_session_id& session_id)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("auth session does not exist");
    }

    BONEFISH_TRACE("detach session: %1%", *session_itr->second);

    BONEFISH_TRACE("cleaning up session identity");
    revoke_access(session_id);

    m_sessions.erase(session_itr);
}

wamp_auth::wamp_hello_result wamp_auth::process_hello_message(
    const wamp_session_id& session_id, wamp_hello_message* hello_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("auth session does not exist");
    }

    auto& session = session_itr->second;

    wamp_hello_details details;
    details.unmarshal(hello_message->get_details());

    if (details.get_authid().empty())
        return wamp_hello_result::REQUIRED;

    if (details.get_authmethods().count(wamp_authmethod_type::WAMPCRA))
    {
        auto auth_identity
            = std::make_unique<wamp_auth_identity>(details.get_authid(), "user", wamp_authmethod_type::WAMPCRA, "dynamic");

        wamp_challenge_extra challenge_extra;
        std::string challenge = make_wampcra_challenge(session_id,
            auth_identity->get_authid(),
            auth_identity->get_authrole(),
            authmethod_type_to_string(auth_identity->get_authmethod()),
            auth_identity->get_authprovider());
        challenge_extra.set_extra("challenge", challenge);

        auth_identity->set_auth_message(challenge);

        auto auth_provider = m_auth_provider.lock();
        if (auth_provider == nullptr)
            return wamp_hello_result::FAILED;

        std::string secret_salt;
        unsigned int secret_keylen;
        unsigned int iterations;
        if (!auth_provider->get_auth_secret_params(details.get_authid(), secret_salt, secret_keylen, iterations))
            return wamp_hello_result::REJECTED;

        challenge_extra.set_extra("salt", secret_salt);
        challenge_extra.set_extra("keylen", secret_keylen);
        challenge_extra.set_extra("iterations", iterations);

        std::unique_ptr<wamp_challenge_message> challenge_message(new wamp_challenge_message);
        challenge_message->set_authmethod(wamp_authmethod_type::WAMPCRA);
        challenge_message->set_extra(challenge_extra.marshal(challenge_message->get_zone()));

        BONEFISH_TRACE("%1%, %2%", *session % *challenge_message);
        if (!session->get_transport()->send_message(std::move(*challenge_message)))
            return wamp_hello_result::FAILED;

        m_session_identity.insert({ session_id, std::move(auth_identity) });
        return wamp_hello_result::CHALLENGE;
    }
    else if (details.get_authmethods().count(wamp_authmethod_type::TICKET))
    {
        auto auth_identity
            = std::make_unique<wamp_auth_identity>(details.get_authid(), "user", wamp_authmethod_type::TICKET, "dynamic");

        wamp_challenge_extra challenge_extra;
        std::unique_ptr<wamp_challenge_message> challenge_message(new wamp_challenge_message);
        challenge_message->set_authmethod(wamp_authmethod_type::TICKET);
        challenge_message->set_extra(challenge_extra.marshal(challenge_message->get_zone()));

        BONEFISH_TRACE("%1%, %2%", *session % *challenge_message);
        if (!session->get_transport()->send_message(std::move(*challenge_message)))
            return wamp_hello_result::FAILED;

        m_session_identity.insert({ session_id, std::move(auth_identity) });
        return wamp_hello_result::CHALLENGE;
    }

    return wamp_hello_result::NOMETHOD;
}

wamp_auth::wamp_auth_result wamp_auth::process_authenticate_message(
    const wamp_session_id& session_id, wamp_authenticate_message* authenticate_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("auth session does not exist");
    }

    auto& session = session_itr->second;

    std::string signature = authenticate_message->get_signature();
    if (signature.empty())
        return wamp_auth_result::DENIED;

    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return wamp_auth_result::DENIED;

    auto& identity = *session_identity_itr->second;

    auto auth_provider = m_auth_provider.lock();
    if (auth_provider == nullptr)
        return wamp_auth_result::FAILED;

    switch (identity.get_authmethod())
    {
        case wamp_authmethod_type::WAMPCRA:
            if (auth_provider
                    ->auth_by_signature(session->get_remote_addr(),
                        "wamp_auth",
                        identity.get_authid(),
                        identity.get_auth_message(),
                        signature,
                        [&identity](auto&& credential)
                        {
                            identity.set_authrole(credential.get_auth_role());
                            identity.set_client_id(credential.get_client_id());
                            identity.set_scopes(credential.scopes());
                            identity.set_authtoken(credential.get_access_token());
                        })
                    .bad())
                return wamp_auth_result::DENIED;
            break;
        case wamp_authmethod_type::TICKET:
            if (auth_provider
                    ->auth_by_token(session->get_remote_addr(),
                        signature,
                        [&identity](auto&& credential)
                        {
                            // сейчас допускаем что в результате аутентификации токеном может смениться первоначальный authid
                            identity.set_authid(credential.get_auth_id());
                            identity.set_authrole(credential.get_auth_role());
                            identity.set_scopes(credential.scopes());
                            identity.set_authtoken(credential.get_access_token());
                        })
                    .bad())
                return wamp_auth_result::DENIED;
            break;
        default:
            return wamp_auth_result::DENIED;
    }

    return wamp_auth_result::APPROVED;
}

bool wamp_auth::get_identity(
    const wamp_session_id& session_id, std::function<void(const wamp_session_id&, const wamp_auth_identity&)> reader) const
{
    if (reader == nullptr)
        return false;

    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return false;

    reader(session_id, *session_identity_itr->second);
    return true;
}

bool wamp_auth::can_subscribe_topic(const wamp_session_id& session_id, std::string_view topic) const
{
    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return false;

    auto& identity = *session_identity_itr->second;

    auto auth_provider = m_auth_provider.lock();
    if (auth_provider == nullptr)
        return false;

    bool authorized = false;

    // топик входит в группу принадлежащих локальному СОМИ ?
    if (topic.starts_with(m_somi_prefix))
    {
        // да, проверяем наличие доступа с помощью внешнего провайдера
        auth_provider->get_auth_scope(
            std::string{ somi::auth::urn::WampTopic } + std::string{ topic.substr(m_somi_prefix.length()) },
            [&authorized, &identity](const auto& urn, const auto& scope)
            {
                BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", urn % scope % identity.get_scopes());

                authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Read);
            });
    }
    else
    {
        // нет, формируем имя области как wamp:x:y:z:...
        somi::access::Scope scope(topic, ".", ":");
        scope.prepend("topic").prepend("wamp");
        BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", topic % scope % identity.get_scopes());
        authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Read);
    }
    return authorized;
}

bool wamp_auth::can_publish_topic(const wamp_session_id& session_id, std::string_view topic) const
{
    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return false;

    auto& identity = *session_identity_itr->second;

    auto auth_provider = m_auth_provider.lock();
    if (auth_provider == nullptr)
        return false;

    bool authorized = false;

    // топик входит в группу принадлежащих локальному СОМИ ?
    if (topic.starts_with(m_somi_prefix))
    {
        // да, проверяем наличие доступа с помощью внешнего провайдера
        auth_provider->get_auth_scope(
            std::string{ somi::auth::urn::WampTopic } + std::string{ topic.substr(m_somi_prefix.length()) },
            [&authorized, &identity](const auto& urn, const auto& scope)
            {
                BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", urn % scope % identity.get_scopes());

                authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Write);
            });
    }
    else
    {
        // нет, формируем имя области как wamp:x:y:z:...
        somi::access::Scope scope(topic, ".", ":");
        scope.prepend("topic").prepend("wamp");
        BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", topic % scope % identity.get_scopes());
        authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Write);
    }
    return authorized;
}

bool wamp_auth::can_register_procedure(const wamp_session_id& session_id, std::string_view procedure) const
{
    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return false;

    auto& identity = *session_identity_itr->second;

    auto auth_provider = m_auth_provider.lock();
    if (auth_provider == nullptr)
        return false;

    bool authorized = false;

    // процедура входит в группу принадлежащих локальному СОМИ ?
    if (procedure.starts_with(m_somi_prefix))
    {
        // да, проверяем наличие доступа с помощью внешнего провайдера
        auth_provider->get_auth_scope(
            std::string{ somi::auth::urn::WampProcedure } + std::string{ procedure.substr(m_somi_prefix.length()) },
            [&authorized, &identity](const auto& urn, const auto& scope)
            {
                BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", urn % scope % identity.get_scopes());

                authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Write);
            });
    }
    else
    {
        // нет, формируем имя области как wamp:rpc:x:y:z:...
        somi::access::Scope scope(procedure, ".", ":");
        scope.prepend("rpc").prepend("wamp");
        BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", procedure % scope % identity.get_scopes());
        authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Write);
    }
    return authorized;
}

bool wamp_auth::can_call_procedure(const wamp_session_id& session_id, std::string_view procedure) const
{
    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr == m_session_identity.end())
        return false;

    auto& identity = *session_identity_itr->second;

    auto auth_provider = m_auth_provider.lock();
    if (auth_provider == nullptr)
        return false;

    bool authorized = false;

    // процедура входит в группу принадлежащих локальному СОМИ ?
    if (procedure.starts_with(m_somi_prefix))
    {
        // да, проверяем наличие доступа с помощью внешнего провайдера
        auth_provider->get_auth_scope(
            std::string{ somi::auth::urn::WampProcedure } + std::string{ procedure.substr(m_somi_prefix.length()) },
            [&authorized, &identity](const auto& urn, const auto& scope)
            {
                BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", urn % scope % identity.get_scopes());

                authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Read);
            });
    }
    else
    {
        // нет, формируем имя области как wamp:rpc:x:y:z:...
        somi::access::Scope scope(procedure, ".", ":");
        scope.prepend("rpc").prepend("wamp");
        BONEFISH_TRACE("check scopes: %1% - %2% ? %3%", procedure % scope % identity.get_scopes());
        authorized = identity.get_scopes().hasAccess(scope, somi::access::Permission::Read);
    }
    return authorized;
}

void wamp_auth::revoke_access(const wamp_session_id& session_id)
{
    auto session_identity_itr = m_session_identity.find(session_id);
    if (session_identity_itr != m_session_identity.end())
    {
        auto& identity = *session_identity_itr->second;
        BONEFISH_TRACE("removing authentication: %1%, identity %2%", session_id % identity);
        if (!identity.get_authtoken().empty())
        {
            auto auth_provider = m_auth_provider.lock();
            if (auth_provider != nullptr)
            {
                auth_provider->auth_revoke_token(identity.get_authtoken(), "access_token");
            }
        }
        m_session_identity.erase(session_identity_itr);
    }
}

std::string wamp_auth::make_wampcra_challenge(const wamp_session_id& session_id,
    std::string_view authid,
    std::string_view authrole,
    std::string_view authmethod,
    std::string_view authprovider) const
{
    // A random value
    std::string nonce;
    if (!somi::crypto::Random::generate_base64(32, nonce))
        throw std::runtime_error("Cannot get random bytes for nonce");

    // the UTC timestamp the authentication was started
    std::string timestamp = epoch2utc8601_str(time(nullptr));

    Json::Value challenge;

    challenge["authid"] = std::string(authid);
    challenge["authrole"] = std::string(authrole);
    challenge["authmethod"] = std::string(authmethod);
    challenge["authprovider"] = std::string(authprovider);
    challenge["nonce"] = nonce;
    challenge["timestamp"] = timestamp;
    challenge["session"] = session_id.id();

    Json::StreamWriterBuilder builder;
    builder["emitUTF8"] = true;
    builder["indentation"] = "";
    return Json::writeString(builder, challenge);
}

}  // namespace bonefish
