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

#ifndef NSSOMI_INTERFACES_APPLICATION_H
#define NSSOMI_INTERFACES_APPLICATION_H

#include <string>
#include <string_view>
#include <optional>
#include <functional>
#include <json/value.h>

namespace somi
{
namespace app
{

struct publication
{
    std::string topic;
    std::string event;
    Json::Value payload;
};

// интерфейс для общения СОМИ с другими приложениями
class IMessaging
{
public:
    typedef unsigned long long pub_id_t;
    typedef unsigned long long sub_id_t;
    typedef std::function<void(const sub_id_t&, const publication&)> event_handler;

    virtual ~IMessaging()
    {
    }

public:
    // постановка документа в очередь на публикацию
    virtual pub_id_t publish(
        const std::string& topic, const std::string& event, const std::string& urn, const std::string& message)
        = 0;
    virtual pub_id_t publish(const std::string& topic, const std::string& event, const Json::Value& document) = 0;
    virtual pub_id_t publish(const std::string& topic, const std::string& event, Json::Value&& document) = 0;

    // оставить заявку на подписку на события в канале
    virtual sub_id_t subscribe(const std::string& topic, event_handler handler) = 0;
    // заявка на подписку существует ?
    virtual bool is_subscribed(const sub_id_t&) const = 0;
    // подписка активна ?
    virtual bool is_subscription_active(const sub_id_t&, std::optional<std::string>&) const = 0;
    // удалить подписку
    virtual void unsubscribe(const sub_id_t& id) = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_APPLICATION_H