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

// абстрактный класс подписки одного клиента на события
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

    typedef std::function<void(Event evt, const std::string& topic, Json::Value&&)> handler_t;

public:
    subscription(const std::string& listener_id, const std::string& topic, handler_t reader)
    : listener_id_(listener_id)
    , topic_(topic)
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

protected:
    const handler_t& handler() const
    {
        return handler_;
    }

private:
    std::string listener_id_;
    std::string topic_;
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

// класс обеспечивающий подписку одного клиента на события происходящие в таблице
template<typename T>
class table_subscription : public subscription
{
public:
    table_subscription(const std::string& listener_id, const std::string& topic, T& entity, handler_t reader)
    : subscription(listener_id, topic, std::move(reader))
    , entity_(entity)
    {
        entity_.addEventListener(T::EventType::kAny,
            get_listener_id(),
            [this](const auto event, const auto& index, const auto& entry, const auto& change_mask, const auto& entry_meta)
            {
                process_event(event, index, entry, change_mask, entry_meta);
            });
    }

    virtual ~table_subscription() override
    {
        entity_.removeEventListener(T::EventType::kAny, get_listener_id());
    }

protected:
    void add(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kAdd, get_topic(), std::move(v));
        }
    }

    void set(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kSet, get_topic(), std::move(v));
        }
    }

    void update(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kUpdate, get_topic(), std::move(v));
        }
    }

    void remove(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kRemove, get_topic(), std::move(v));
        }
    }

private:
    T& entity_;

    void process_event(const typename T::EventType event_type,
        const typename T::index_type& index,
        const typename T::entry_type& entry,
        const typename T::entry_type::ChangeMask& change_mask,
        const EntryMeta& entry_meta) const
    {
        switch (event_type)
        {
            case T::EventType::kAdd:
            {
                Json::Value doc;
                OFCondition cond = entry_to_json(doc, entry, change_mask, entry_meta, index);
                if (cond.good())
                    add(std::move(doc));
            }
            break;
            case T::EventType::kSet:
            {
                Json::Value doc;
                OFCondition cond = entry_to_json(doc, entry, change_mask, entry_meta, index);
                if (cond.good())
                    set(std::move(doc));
            }
            break;
            case T::EventType::kUpdate:
            {
                Json::Value doc;
                OFCondition cond = entry_to_json(doc, entry, change_mask, entry_meta, index);
                if (cond.good())
                    update(std::move(doc));
            }
            break;
            case T::EventType::kRemove:
            {
                Json::Value doc;
                OFCondition cond = entry_to_json(doc, entry, change_mask, entry_meta, index);
                if (cond.good())
                    remove(std::move(doc));
            }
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
    scalar_subscription(const std::string& listener_id, const std::string& topic, T& entity, handler_t reader)
    : subscription(listener_id, topic, std::move(reader))
    , entity_(entity)
    {
        entity_.addEventListener(T::EventType::kAny,
            get_listener_id(),
            [this](const auto event, const auto& scalar, const auto& scalar_meta)
            {
                process_event(event, scalar, scalar_meta);
            });
    }

    virtual ~scalar_subscription() override
    {
        entity_.removeEventListener(T::EventType::kAny, get_listener_id());
    }

protected:
    void set(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kSet, get_topic(), std::move(v));
        }
    }

    void update(Json::Value&& v) const
    {
        if (handler() != nullptr)
        {
            handler()(subscription::Event::kUpdate, get_topic(), std::move(v));
        }
    }

private:
    T& entity_;

    void process_event(
        const typename T::EventType event_type, const typename T::scalar_type& scalar, const ScalarMeta& scalar_meta) const
    {
        switch (event_type)
        {
            case T::EventType::kSet:
                set(to_json(scalar, scalar_meta));
                break;
            case T::EventType::kUpdate:
                update(to_json(scalar, scalar_meta));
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