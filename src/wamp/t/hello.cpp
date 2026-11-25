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
#include <somi/auth/provider.h>
#include <somi/auth/error.h>
#include <somi/wamp/library.h>
#include <somi/wamp/client.h>
#include <somi/crypto/pbkdf2hmacstr.h>
#include <somi/crypto/hmac.h>
#include <somi/invocable.h>
#include <bonefish/trace/trace.hpp>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/oflog/logmacro.h>
#include <boost/container/detail/std_fwd.hpp>
#include <somi/auth/access.h>
#include <somi/interface/app.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <map>
#include <chrono>
#include <thread>
#include <iostream>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "json/value.h"

/** комплексный тест раутера и клиента:
 * запуск WAMP раутера
 * инициализация двух клиентов
 * соединение клиентов с раутером аутентификация wampcra
 * один клиент посылает публикацию
 * второй получает и проверяет содержимое
 */

extern OFLogger testLogger;

NSTEST(WAMP_ROUTER)
{
    using namespace std::string_literals;

    bonefish::trace::set_enabled(true);

    const std::string K_WAMP_ROUTER_RAW_ADDRESS = "tcp://[::]:0";
    // const std::string K_WAMP_ROUTER_WS_ADDRESS = "tcp://[::]:0";
    const std::string K_WAMP_ROUTER_WS_ADDRESS = "ws://[::]:0/somi";

    const unsigned max_sessions_per_router_allowed = 10;

    const unsigned wampcra_secret_iterations = 300000;

    class nstest_wamp_router_auth_provider : public somi::auth::provider
    {
    public:
        struct secret_params
        {
            unsigned iterations;
            unsigned key_len;
            std::string secret;
        };

    public:
        nstest_wamp_router_auth_provider(const std::vector<std::pair<std::string, secret_params>>& creds)
        {
            for (const auto& c : creds)
            {
                m_test_creds.emplace(std::piecewise_construct,
                    std::forward_as_tuple(c.first),
                    std::forward_as_tuple("sha256", c.second.iterations, c.second.key_len, c.second.secret));
            }
            for (const auto& c : m_test_creds)
            {
                OFLOG_WARN(testLogger, "test key: " << c.second.key());
            }
        }

    protected:
        bool get_auth_secret_params(
            const std::string& authid, std::string& secret_salt, unsigned int& secret_keylen, unsigned int& iterations) override
        {
            auto it = m_test_creds.find(authid);
            if (it == m_test_creds.end())
            {
                // неизвестный нам идентификатор, создаём ложный набор для имитации наличия записи
                secret_salt = "Hello World!";
                iterations = wampcra_secret_iterations;
                secret_keylen = 32;
                return true;
            }
            secret_salt = it->second.get_salt();
            iterations = it->second.get_iterations();
            secret_keylen = it->second.get_keylen();

            return true;
        }

        OFCondition auth_by_signature([[maybe_unused]] const std::string& host_id,
            const std::string& client_id,
            const std::string& authid,
            std::string_view message,
            std::string_view signature,
            const std::function<void(somi::access::Credential&& credential)>& reader) override
        {
            // принимаем запросы только от wamp авторизатора
            if (client_id != "wamp_auth")
                return EC_AuthIllegalParameter;

            if (signature.empty())
                return EC_AuthMissingParameter;

            auto it = m_test_creds.find(authid);
            if (it == m_test_creds.end())
            {
                return EC_AuthorizationInvalid;
            }

            OFLOG_WARN(testLogger, "validate remote signature: " << signature);
            OFLOG_WARN(testLogger, "message: " << message);

            // для WAMPCRA итоговый секретный ключ обязан быть закодирован в виде base64
            std::string wampcra_key = it->second.key_base64();
            somi::crypto::HmacSHA256 hmac(wampcra_key, message);
            // для WAMPCRA подпись представлена в виде base64
            std::string valid_signature = hmac.digest_base64();

            OFLOG_WARN(testLogger, "local signature: " << hmac.digest_base64());

            if (valid_signature != signature)
                return EC_AuthorizationInvalid;

            if (reader)
            {
                somi::access::Credential c{ true, "tester", "00000000-0000-4000-8000-000000000001", authid, "user", {} };
                // даём доступ на топики начинающиеся с ru.novoscript.
                c.assignScope(somi::access::Scope("wamp:topic:ru:novoscript.write"));
                reader(std::move(c));
            }

            return EC_Normal;
        }

    private:
        std::map<std::string, somi::crypto::PBKDF2_HMAC_String> m_test_creds;
    };

    std::shared_ptr<somi::auth::provider> auth_provider = std::make_shared<nstest_wamp_router_auth_provider>(
        std::vector<std::pair<std::string, nstest_wamp_router_auth_provider::secret_params>>{
            { "client1", { wampcra_secret_iterations, 32, "secret1" } },
            { "client2", { wampcra_secret_iterations, 32, "secret2" } } });

    somi::scope_guard stop_guard(
        []
        {
            somi::wamp::stop();
            somi::wamp::free();
        });

    NSCHECK(somi::wamp::init(SomiLogger(),
        auth_provider,
        somi::net::Address(K_WAMP_ROUTER_RAW_ADDRESS),
        somi::net::Address(K_WAMP_ROUTER_WS_ADDRESS),
        max_sessions_per_router_allowed,
        "somi",
        "somi."));
    NSCHECK(somi::wamp::start());
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    NSDIAG(somi::wamp::get_raw_listener_url().toString());
    NSDIAG(somi::wamp::get_ws_listener_url().toString());

    unsigned int connect_timeout = 5000;
    unsigned int channel_timeout = 5000;

#if 1
    auto client1 = somi::wamp::client::create(SomiLogger(),
        somi::wamp::get_io_context(),
        somi::wamp::get_raw_listener_url(),
        "somi",
        "wampcra",
        "client1",
        "secret1",
        "ru.novoscript.somi.",
        connect_timeout,
        channel_timeout);
    auto client2 = somi::wamp::client::create(SomiLogger(),
        somi::wamp::get_io_context(),
        somi::wamp::get_ws_listener_url(),
        "somi",
        "wampcra",
        "client2",
        "secret2",
        "ru.novoscript.somi.",
        connect_timeout,
        channel_timeout);
#else
    // конфигурация для внешнего crossbar.io маршрутизатора
    auto client1 = somi::wamp::client::create(SomiLogger(),
        somi::wamp::get_io_context(),
        somi::net::Address("ws://172.16.1.10:8080/ws"),
        "realm1",
        "wampcra",
        "client1",
        "secret1",
        "ru.novoscript.somi.",
        connect_timeout,
        channel_timeout);

    auto client2 = somi::wamp::client::create(SomiLogger(),
        somi::wamp::get_io_context(),
        somi::net::Address("tcp://172.16.1.10:8081"),
        "realm1",
        "wampcra",
        "client2",
        "secret2",
        "ru.novoscript.somi.",
        connect_timeout,
        channel_timeout);
#endif

    client1->start();
    client2->start();

    client1->enable();
    client2->enable();

    std::promise<somi::app::publication> pub_promise;
    std::future<somi::app::publication> pub_future = pub_promise.get_future();

    // подписываемся на топик на который у нас есть права
    auto subid = client1->subscribe("topic",
        [&pub_promise]([[maybe_unused]] const auto& sub_id, const auto& publication)
        {
            pub_promise.set_value(publication);
        });

    {
        // 5 секунд ждём появления активной подписки
        std::optional<std::string> sub_error;
        NSCHECK_WAIT(client1->is_subscription_active(subid, sub_error), 5000);
    }

    client2->publish("topic", "send", "somi:test:message:0", "hello world!"s);

    // 5 секунд ждём поступления тестовой публикации
    NSCHECK(pub_future.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    auto publication = pub_future.get();
    NSCHECK(publication.topic == "topic" && publication.payload["urn"] == "somi:test:message:0"
        && publication.payload["value"].asString() == "hello world!"s);

    // подписываемся на топик на который у нас есть НЕТ прав
    client1->set_use_prefix(false);
    auto subid2 = client1->subscribe("com.novoscript.somi.topic",
        [&pub_promise]([[maybe_unused]] const auto& sub_id, const auto& publication_)
        {
            pub_promise.set_value(publication_);
        });

    // 5 секунд ждём появления ожидаемой ошибки
    {
        std::optional<std::string> sub_error;
        NSCHECK_WAIT((!client1->is_subscription_active(subid2, sub_error) && sub_error.has_value()), 5000);
        NSDIAG("WAMP subscription error: " << sub_error.value());
    }

    client1->disable();
    client2->disable();

    client1->stop();
    client2->stop();

    client1.reset();
    client2.reset();

    // остановка сервера происходит через stop_guard (см выше)
    return 0;
}
