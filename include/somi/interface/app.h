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
    std::string urn;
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
    virtual pub_id_t publish(
        const std::string& topic, const std::string& event, const std::string& urn, const Json::Value& document)
        = 0;
    virtual pub_id_t publish(const std::string& topic, const std::string& event, const std::string& urn, Json::Value&& document)
        = 0;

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