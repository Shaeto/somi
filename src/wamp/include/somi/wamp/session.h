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

#ifndef NSSOMI_WAMP_SESSION_H
#define NSSOMI_WAMP_SESSION_H

#include <autobahn/autobahn.hpp>

#include <somi/crypto/hmac.h>
#include <somi/crypto/pbkdf2hmacstr.h>

namespace somi
{

namespace wamp
{

// Переопределяем сессию для поддержки обработчика Challenge-Response
class authenticated_session : public autobahn::wamp_session
{
public:
    authenticated_session(boost::asio::io_context& io, std::string secret)
    : autobahn::wamp_session(io)
    , m_secret(std::move(secret))
    {
    }

protected:
    // Этот метод вызывается автоматически при получении CHALLENGE от роутера
    boost::future<autobahn::wamp_authenticate> on_challenge(const autobahn::wamp_challenge& challenge) override
    {
        if (challenge.authmethod() == "wampcra")
        {
            std::string key_to_use = m_secret;

            // Проверяем, прислал ли роутер параметры для "соления" (Salted WAMP-CRA)
            if (!challenge.salt().empty())
            {
                // Извлекаем итерации (по умолчанию в WAMP принято 1000, если нет значения)
                unsigned int iterations = challenge.iterations() > 0 ? static_cast<unsigned int>(challenge.iterations()) : 1000;

                // Длина ключа (по умолчанию 32 байта для SHA256)
                unsigned int keylen = challenge.keylen() > 0 ? static_cast<unsigned int>(challenge.keylen()) : 32;

                // Вычисляем соленый ключ, который заменит исходный секрет
                key_to_use
                    = somi::crypto::PBKDF2_HMAC_String("sha256", iterations, keylen, challenge.salt(), m_secret).key_base64();
            }

            // Вычисляем подпись HMAC-SHA256
            std::string signature = somi::crypto::HmacSHA256(key_to_use, challenge.challenge()).digest_base64();

            // Возвращаем структуру с подписью
            boost::promise<autobahn::wamp_authenticate> promise;
            promise.set_value(autobahn::wamp_authenticate(signature));
            return promise.get_future();
        }
        else if (challenge.authmethod() == "ticket")
        {
            // Возвращаем структуру с секретным билетом для аутентификации
            boost::promise<autobahn::wamp_authenticate> promise;
            promise.set_value(autobahn::wamp_authenticate(m_secret));
            return promise.get_future();
        }

        throw std::runtime_error("Only wampcra and ticket supported");
    }

private:
    std::string m_secret;
};

}  // namespace wamp
}  // namespace somi

#endif  // NSSOMI_WAMP_SESSION_H