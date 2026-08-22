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

#ifndef NSSOMI_PROPERTIES_SUBSCRIPTION_H
#define NSSOMI_PROPERTIES_SUBSCRIPTION_H

#include <somi/properties/entity.h>

#include <json/value.h>
#include <memory>
#include <vector>
#include <utility>

namespace somi
{

namespace props
{

class subscription
{
public:
    enum class Event : uint8_t
    {
        kAdd,
        kSet,
        kUpdate,
        kRemove
    };

    typedef std::function<void(Event evt, const std::string& topic, const std::string& urn, Json::Value&&)> handler_t;

public:
    subscription(const std::string& listener_id, const std::string& topic, const std::string& urn, handler_t reader)
    : listener_id_(listener_id)
    , topic_(topic)
    , urn_(urn)
    , handler_(std::move(reader))
    {
    }

    virtual ~subscription()
    {
    }

    const std::string& get_listener_id() const
    {
        return listener_id_;
    }

    const std::string& get_topic() const
    {
        return topic_;
    }

    const std::string& get_urn() const
    {
        return urn_;
    }

protected:
    const handler_t& handler() const
    {
        return handler_;
    }

private:
    std::string listener_id_;
    std::string topic_;
    std::string urn_;
    handler_t handler_;
};

constexpr std::string_view to_string_view(subscription::Event event)
{
    switch (event)
    {
        case subscription::Event::kAdd:
            return "add";
        case subscription::Event::kSet:
            return "set";
        case subscription::Event::kUpdate:
            return "update";
        case subscription::Event::kRemove:
            return "remove";
    }
    return std::string_view{};
}

inline std::string to_string(subscription::Event event)
{
    return std::string{ to_string_view(event) };
}

template<typename T>
class table_subscription : public subscription
{
public:
    table_subscription(
        const std::string& listener_id, const std::string& topic, const std::string& urn, T& entity, handler_t reader)
    : subscription(listener_id, topic, urn, std::move(reader))
    , entity_(entity)
    {
        entity_.addEventListener(T::EventType::kAny,
            get_listener_id(),
            [this](const auto event, const auto& index, const auto& entry)
            {
                process_event(event, index, entry);
            });
    }

    virtual ~table_subscription() override
    {
        entity_.removeEventListener(T::EventType::kAny, get_listener_id());
    }

protected:
    void add(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kAdd, get_topic(), get_urn(), std::move(v));
        }
    }

    void set(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kSet, get_topic(), get_urn(), std::move(v));
        }
    }

    void update(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kUpdate, get_topic(), get_urn(), std::move(v));
        }
    }

    void remove(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kRemove, get_topic(), get_urn(), std::move(v));
        }
    }

private:
    T& entity_;

    void process_event(const typename T::EventType event_type,
        [[maybe_unused]] const typename T::index_type& index,
        [[maybe_unused]] const typename T::entry_type& entry) const
    {
        switch (event_type)
        {
            case T::EventType::kAdd:
                add(to_json(entry, false));
                break;
            case T::EventType::kSet:
                set(to_json(entry, false));
                break;
            case T::EventType::kUpdate:
                update(to_json(entry, false));
                break;
            case T::EventType::kRemove:
                remove(to_json(entry, false));
                break;
            default:
                break;
        }
    }
};

template<typename T>
class scalar_subscription : public subscription
{
public:
    scalar_subscription(
        const std::string& listener_id, const std::string& topic, const std::string& urn, T& entity, handler_t reader)
    : subscription(listener_id, topic, urn, std::move(reader))
    , entity_(entity)
    {
        entity_.addEventListener(T::EventType::kAny,
            get_listener_id(),
            [this](const auto event, const auto& scalar)
            {
                process_event(event, scalar);
            });
    }

    virtual ~scalar_subscription() override
    {
        entity_.removeEventListener(T::EventType::kAny, get_listener_id());
    }

protected:
    void set(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kSet, get_topic(), get_urn(), std::move(v));
        }
    }

    void update(Json::Value&& v) const
    {
        if (handler() != nullptr) {
            handler()(subscription::Event::kUpdate, get_topic(), get_urn(), std::move(v));
        }
    }

private:
    T& entity_;

    void process_event(const typename T::EventType event_type,
        [[maybe_unused]] const typename T::scalar_type& scalar) const
    {
        switch (event_type)
        {
            case T::EventType::kSet:
                set(to_json(scalar));
                break;
            case T::EventType::kUpdate:
                update(to_json(scalar));
                break;
            default:
                break;
        }
    }
};

class subscriptions
{
public:
    subscriptions()
    {
    }

    template<typename T>
    void push_back(T&& sub)
    {
        m_subs.push_back(std::forward<T>(sub));
    }

private:
    std::vector<std::unique_ptr<subscription>> m_subs;
};

}
}
#endif  // NSSOMI_PROPERTIES_SUBSCRIPTION_H