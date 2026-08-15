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

#include <bonefish/router/wamp_router_impl.hpp>
#include <bonefish/broker/wamp_broker.hpp>
#include <bonefish/dealer/wamp_dealer.hpp>
#include <bonefish/auth/wamp_auth.hpp>
#include <bonefish/auth/wamp_auth_identity.hpp>
#include <bonefish/identifiers/wamp_session_id.hpp>
#include <bonefish/identifiers/wamp_session_id_generator.hpp>
#include <bonefish/identifiers/wamp_session_id_factory.hpp>
#include <bonefish/messages/wamp_abort_message.hpp>
#include <bonefish/messages/wamp_error_message.hpp>
#include <bonefish/messages/wamp_goodbye_message.hpp>
#include <bonefish/messages/wamp_hello_message.hpp>
#include <bonefish/messages/wamp_authenticate_message.hpp>
#include <bonefish/messages/wamp_publish_message.hpp>
#include <bonefish/messages/wamp_subscribe_message.hpp>
#include <bonefish/messages/wamp_unsubscribe_message.hpp>
#include <bonefish/messages/wamp_register_message.hpp>
#include <bonefish/messages/wamp_call_message.hpp>
#include <bonefish/messages/wamp_welcome_details.hpp>
#include <bonefish/messages/wamp_welcome_message.hpp>
#include <bonefish/roles/wamp_role.hpp>
#include <bonefish/roles/wamp_role_type.hpp>
#include <bonefish/session/wamp_session.hpp>
#include <bonefish/trace/trace.hpp>

#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace bonefish
{

wamp_router_impl::wamp_router_impl(boost::asio::io_context& io_service,
    const std::string& realm,
    const std::weak_ptr<somi::auth::provider>& auth_provider,
    unsigned int max_sessions_allowed,
    std::string_view somi_prefix)
: m_realm(realm)
, m_auth(somi_prefix, auth_provider)
, m_broker(realm)
, m_dealer(io_service)
, m_welcome_details()
, m_session_id_generator(wamp_session_id_factory::create(realm))
, m_sessions()
, m_max_sessions_allowed(max_sessions_allowed)
{
    // Setup the broker role and supported features
    wamp_role broker_role(wamp_role_type::BROKER);

    m_welcome_details.add_role(std::move(broker_role));

    // Setup the dealer role and supported features
    wamp_role_features dealer_features;
    dealer_features.set_attribute("progressive_call_results", true);
    dealer_features.set_attribute("call_timeout", true);

    wamp_role dealer_role(wamp_role_type::DEALER);
    dealer_role.set_features(std::move(dealer_features));

    m_welcome_details.add_role(std::move(dealer_role));
}

wamp_router_impl::~wamp_router_impl()
{
}

const std::string& wamp_router_impl::get_realm() const
{
    return m_realm;
}

const std::shared_ptr<wamp_session_id_generator>& wamp_router_impl::get_session_id_generator() const
{
    return m_session_id_generator;
}

bool wamp_router_impl::can_create_session() const
{
    return m_max_sessions_allowed == 0 || (m_sessions.size() <= m_max_sessions_allowed);
}

bool wamp_router_impl::has_session(const wamp_session_id& session_id) const
{
    return m_sessions.find(session_id) != m_sessions.end();
}

void wamp_router_impl::close_session(const wamp_session_id& session_id, const std::string& reason)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    BONEFISH_TRACE("closing session: %1%", *session_itr->second);
    auto& session = session_itr->second;
    if (session->get_state() == wamp_session_state::OPEN)
    {
        wamp_goodbye_message goodbye_message;
        goodbye_message.set_reason(reason);
        session->set_state(wamp_session_state::CLOSING);

        BONEFISH_TRACE("%1%, %2%", *session % goodbye_message);
        session->get_transport()->send_message(std::move(goodbye_message));
    }
}

bool wamp_router_impl::attach_session(const std::shared_ptr<wamp_session>& session)
{
    BONEFISH_TRACE("attaching session: %1%", *session);
    auto result = m_sessions.insert(std::make_pair(session->get_session_id(), session));

    if (result.second)
    {
        m_auth.attach_session(session);

        if (session->get_role(wamp_role_type::CALLER) || session->get_role(wamp_role_type::CALLEE))
        {
            m_dealer.attach_session(session);
        }

        if (session->get_role(wamp_role_type::SUBSCRIBER) || session->get_role(wamp_role_type::PUBLISHER))
        {
            m_broker.attach_session(session);
        }

        return true;
    }

    BONEFISH_TRACE("failed to attach session: %1%", *session);

    return false;
}

bool wamp_router_impl::detach_session(const wamp_session_id& session_id)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        return false;
    }

    const auto& session = session_itr->second;

    if (session->get_role(wamp_role_type::CALLER) || session->get_role(wamp_role_type::CALLEE))
    {
        m_dealer.detach_session(session_id);
    }

    if (session->get_role(wamp_role_type::SUBSCRIBER) || session->get_role(wamp_role_type::PUBLISHER))
    {
        m_broker.detach_session(session_id);
    }

    m_auth.detach_session(session_id);

    m_sessions.erase(session_itr);

    return true;
}

void wamp_router_impl::process_hello_message(const wamp_session_id& session_id, wamp_hello_message* hello_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    BONEFISH_TRACE("%1%, %2%", *session % *hello_message);
    if (session->get_state() != wamp_session_state::NONE)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.session_already_open");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    session->set_state(wamp_session_state::AUTHENTICATING);

    const auto& roles = session->get_roles();
    if (roles.empty())
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.invalid_roles");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    wamp_auth::wamp_hello_result hr = m_auth.process_hello_message(session_id, hello_message);
    switch (hr)
    {
        case wamp_auth::wamp_hello_result::FAILED:
        {
            wamp_abort_message abort_message;
            abort_message.set_reason("wamp.error.authentication_failed");
            BONEFISH_TRACE("%1%, %2%", *session % abort_message);
            session->get_transport()->send_message(std::move(abort_message));
            return;
        }
        case wamp_auth::wamp_hello_result::REJECTED:
        {
            wamp_abort_message abort_message;
            abort_message.set_reason("wamp.error.authentication_rejected");
            BONEFISH_TRACE("%1%, %2%", *session % abort_message);
            session->get_transport()->send_message(std::move(abort_message));
            return;
        }
        case wamp_auth::wamp_hello_result::NOMETHOD:
        {
            wamp_abort_message abort_message;
            abort_message.set_reason("wamp.error.no_matching_auth_method");
            BONEFISH_TRACE("%1%, %2%", *session % abort_message);
            session->get_transport()->send_message(std::move(abort_message));
            return;
        }
        case wamp_auth::wamp_hello_result::REQUIRED:
        {
            wamp_abort_message abort_message;
            abort_message.set_reason("wamp.error.authentication_required");
            BONEFISH_TRACE("%1%, %2%", *session % abort_message);
            session->get_transport()->send_message(std::move(abort_message));
            return;
        }
        case wamp_auth::wamp_hello_result::CHALLENGE:
            return;
        case wamp_auth::wamp_hello_result::CONFIRMED:
            break;
    }

    session->set_state(wamp_session_state::OPEN);

    wamp_welcome_message welcome_message;
    welcome_message.set_session_id(session_id);
    welcome_message.set_details(m_welcome_details.marshal(welcome_message.get_zone()));

    // If we fail to send the welcome message it is most likely that the
    // underlying network connection has been closed/lost which means
    // that the component is no longer reachable on this session. So all
    // we do here is trace the fact that this event occured.
    BONEFISH_TRACE("%1%, %2%", *session % welcome_message);
    if (!session->get_transport()->send_message(std::move(welcome_message)))
    {
        BONEFISH_TRACE("failed to send the welcome message: network failure");
    }
}

void wamp_router_impl::process_authenticate_message(
    const wamp_session_id& session_id, wamp_authenticate_message* authenticate_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    BONEFISH_TRACE("%1%, %2%", *session % *authenticate_message);
    if (session->get_state() != wamp_session_state::AUTHENTICATING)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    wamp_auth::wamp_auth_result ar = m_auth.process_authenticate_message(session_id, authenticate_message);

    if (ar != wamp_auth::wamp_auth_result::APPROVED)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.authentication_denied");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    wamp_welcome_message welcome_message;
    welcome_message.set_session_id(session_id);
    wamp_welcome_details welcome_details(m_welcome_details);

    if (!m_auth.get_identity(session_id,
            [&welcome_details](const auto& session_id, const auto& identity)
            {
                welcome_details.set_extra("authid", identity.get_authid());
                welcome_details.set_extra("authrole", identity.get_authrole());
                welcome_details.set_extra("authmethod", authmethod_type_to_string(identity.get_authmethod()));
                welcome_details.set_extra("authprovider", identity.get_authprovider());
                BONEFISH_TRACE("%1%", identity);
            }))
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.authentication_failed");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }
    welcome_message.set_details(welcome_details.marshal(welcome_message.get_zone()));

    session->set_state(wamp_session_state::OPEN);

    BONEFISH_TRACE("%1%, %2%", *session % welcome_message);
    if (!session->get_transport()->send_message(std::move(welcome_message)))
    {
        BONEFISH_TRACE("failed to send the welcome message: network failure");
    }
}

void wamp_router_impl::process_goodbye_message(const wamp_session_id& session_id, wamp_goodbye_message* goodbye_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() == wamp_session_state::AUTHENTICATING || session->get_state() == wamp_session_state::OPEN)
    {
        wamp_goodbye_message message;
        message.set_reason("wamp.error.goodbye_and_out");
        session->set_state(wamp_session_state::CLOSED);

        BONEFISH_TRACE("%1%, %2%", *session % goodbye_message);
        if (!session->get_transport()->send_message(std::move(message)))
        {
            BONEFISH_TRACE("failed to send goodbye message to component: network failure");
        }
    }
    else if (session->get_state() == wamp_session_state::CLOSING)
    {
        session->set_state(wamp_session_state::CLOSED);
    }
    else
    {
        throw std::logic_error("session already closed");
    }
}

void wamp_router_impl::process_call_message(const wamp_session_id& session_id, wamp_call_message* call_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    std::string procedure = call_message->get_procedure();
    bool authorized = m_auth.can_call_procedure(session_id, procedure);
    if (!authorized)
    {
        wamp_error_message error_message;
        error_message.set_request_type(wamp_message_type::CALL);
        error_message.set_request_id(call_message->get_request_id());
        error_message.set_error("wamp.error.not_authorized");
        BONEFISH_TRACE("%1%, %2%", *session % error_message);
        session->get_transport()->send_message(std::move(error_message));
        return;
    }

    m_dealer.process_call_message(session_id, call_message);
}

void wamp_router_impl::process_error_message(const wamp_session_id& session_id, wamp_error_message* error_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    const auto request_type = error_message->get_request_type();
    if (request_type == wamp_message_type::INVOCATION)
    {
        m_dealer.process_error_message(session_id, error_message);
    }
    else
    {
        throw std::logic_error("received an unexpected error message");
    }
}

void wamp_router_impl::process_publish_message(const wamp_session_id& session_id, wamp_publish_message* publish_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    std::string topic = publish_message->get_topic();
    bool authorized = m_auth.can_publish_topic(session_id, topic);
    if (!authorized)
    {
        wamp_error_message error_message;
        error_message.set_request_type(wamp_message_type::PUBLISH);
        error_message.set_request_id(publish_message->get_request_id());
        error_message.set_error("wamp.error.not_authorized");
        BONEFISH_TRACE("%1%, %2%", *session % error_message);
        session->get_transport()->send_message(std::move(error_message));
        return;
    }

    m_broker.process_publish_message(session_id, publish_message);
}

void wamp_router_impl::process_register_message(const wamp_session_id& session_id, wamp_register_message* register_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    std::string procedure = register_message->get_procedure();
    bool authorized = m_auth.can_register_procedure(session_id, procedure);
    if (!authorized)
    {
        wamp_error_message error_message;
        error_message.set_request_type(wamp_message_type::REGISTER);
        error_message.set_request_id(register_message->get_request_id());
        error_message.set_error("wamp.error.not_authorized");
        BONEFISH_TRACE("%1%, %2%", *session % error_message);
        session->get_transport()->send_message(std::move(error_message));
        return;
    }

    m_dealer.process_register_message(session_id, register_message);
}

void wamp_router_impl::process_subscribe_message(const wamp_session_id& session_id, wamp_subscribe_message* subscribe_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    std::string topic = subscribe_message->get_topic();
    bool authorized = m_auth.can_subscribe_topic(session_id, topic);
    if (!authorized)
    {
        wamp_error_message error_message;
        error_message.set_request_type(wamp_message_type::SUBSCRIBE);
        error_message.set_request_id(subscribe_message->get_request_id());
        error_message.set_error("wamp.error.not_authorized");
        BONEFISH_TRACE("%1%, %2%", *session % error_message);
        session->get_transport()->send_message(std::move(error_message));
        return;
    }

    m_broker.process_subscribe_message(session_id, subscribe_message);
}

void wamp_router_impl::process_unregister_message(
    const wamp_session_id& session_id, wamp_unregister_message* unregister_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    m_dealer.process_unregister_message(session_id, unregister_message);
}

void wamp_router_impl::process_unsubscribe_message(
    const wamp_session_id& session_id, wamp_unsubscribe_message* unsubscribe_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    m_broker.process_unsubscribe_message(session_id, unsubscribe_message);
}

void wamp_router_impl::process_yield_message(const wamp_session_id& session_id, wamp_yield_message* yield_message)
{
    auto session_itr = m_sessions.find(session_id);
    if (session_itr == m_sessions.end())
    {
        throw std::logic_error("session does not exist");
    }

    auto& session = session_itr->second;
    if (session->get_state() != wamp_session_state::OPEN)
    {
        wamp_abort_message abort_message;
        abort_message.set_reason("wamp.error.protocol_violation");
        BONEFISH_TRACE("%1%, %2%", *session % abort_message);
        session->get_transport()->send_message(std::move(abort_message));
        return;
    }

    m_dealer.process_yield_message(session_id, yield_message);
}

}  // namespace bonefish
