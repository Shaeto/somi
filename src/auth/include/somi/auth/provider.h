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

#ifndef NSSOMI_AUTH_PROVIDER_H
#define NSSOMI_AUTH_PROVIDER_H

#include <somi/auth/access.h>
#include <dcmtk/ofstd/ofcond.h>
#include <string>
#include <string_view>
#include <functional>

namespace somi
{
namespace auth
{

class provider
{
public:
    provider();
    virtual ~provider();

    /** получить область авторизации
     * @param urn строка указывающая на ресурс
     * @param scope объект область авторизации
     * @return статус исполнения, true область найдена и предоставлена
     */
    virtual bool get_auth_scope(
        std::string_view urn, const std::function<void(std::string_view urn, const somi::access::Scope& scope)>& reader);

    /** получить параметры секретного ключа связанного с аутентификационным идентификатором
     * @return статус исполнения, true параметры найдены и предоставлены
     */
    virtual bool get_auth_secret_params(
        const std::string& authid, std::string& secret_salt, unsigned int& secret_keylen, unsigned int& iterations);

    /** провести аутентификацию подписью (signature) полученной из сообщения (message) с помощью HMAC-SHA256
     * с помощью секретного ключа связанного с аутентификационным идентификатором
     * @param host_id строка идентификатор обратившегося устройства
     * @param client_id строка идентификатор клиентского приложения
     * @param authid строка идентификатор аутентификации
     * @param message строка сообщение для подписи
     * @param signature строка подпись сообщения предоставленная для подтверждения аутентификации
     * @return статус аутентификации, EC_Normal если подпись подтверждена
     */
    virtual OFCondition auth_by_signature(const std::string& host_id,
        const std::string& client_id,
        const std::string& authid,
        std::string_view message,
        std::string_view signature,
        const std::function<void(somi::access::Credential&& credential)>& reader);

    /** провести аутентификацию секретом (пароль/секретная фраза)
     * @param host_id строка идентификатор обратившегося устройства
     * @param client_id строка идентификатор клиентского приложения
     * @param authid строка идентификатор аутентификации
     * @param secret строка предъявленный токен
     * @return статус аутентификации, EC_Normal если токен подтвержден
     */
    virtual OFCondition auth_by_secret(const std::string& host_id,
        const std::string& client_id,
        const std::string& authid,
        std::string_view secret,
        const std::function<void(somi::access::Credential&& credential)>& reader);

    /** провести аутентификацию токеном (Bearer-аутентификация)
     * @param host_id строка идентификатор обратившегося устройства
     * @param access_token строка предъявленный токен
     * @return статус аутентификации, EC_Normal если токен подтвержден
     */
    virtual OFCondition auth_by_token(const std::string& host_id,
        const std::string& access_token,
        const std::function<void(somi::access::Credential&& credential)>& reader);

    /** обновление токена доступа
     */
    virtual OFCondition auth_refresh_token(const std::string& host_id,
        const std::string& client_id,
        const std::string& refresh_token,
        const std::function<void(const std::string& access_token,
            unsigned int access_token_expires_in,
            const std::string& refresh_token,
            unsigned int refresh_token_expires_in,
            const somi::access::Scopes& scopes)>& reader);

    /** отзыв токена доступа
     * @param token строка предъявленный токен (access или refresh)
     * @return статус исполнения, EC_Normal если токен удалён
     */
    virtual OFCondition auth_revoke_token(const std::string& token, std::string_view token_type_hint);

    /** получить токен суперадминистратора
     * @return статус исполнения, EC_Normal если токен доступен
     */
    virtual OFCondition auth_get_supervisor_token(std::string& token);

    /** OAuth 2.0 Token Introspection (RFC 7662)
     * @param host_id строка идентификатор обратившегося устройства
     * @param client_id строка идентификатор клиентского приложения
     * @param client_secret строка секретная фраза клиента
     * @param token строка токен предъявленный для проверки
     * @param token_type_hint строка подсказка о типе токена
     * @return статус аутентификации, EC_Normal если токен подтвержден
     */
    virtual OFCondition auth_introspect(const std::string& host_id,
        const std::string& client_id,
        const std::string& client_secret,
        const std::string& token,
        const std::string& token_type_hint,
        const std::function<void(somi::access::Credential&& credential)>& reader);
};

inline provider::provider()
{
}

inline provider::~provider()
{
}

inline OFCondition provider::auth_refresh_token([[maybe_unused]] const std::string& host_id,
    [[maybe_unused]] const std::string& client_id,
    [[maybe_unused]] const std::string& refresh_token,
    [[maybe_unused]] const std::function<void(const std::string& access_token,
        unsigned int access_token_expires_in,
        const std::string& refresh_token,
        unsigned int refresh_token_expires,
        const somi::access::Scopes& scopes)>& reader)
{
    return EC_NotYetImplemented;
}

inline OFCondition provider::auth_revoke_token(
    [[maybe_unused]] const std::string& token, [[maybe_unused]] std::string_view token_type_hint)
{
    return EC_NotYetImplemented;
}

inline bool provider::get_auth_scope([[maybe_unused]] std::string_view urn,
    [[maybe_unused]] const std::function<void(std::string_view urn, const somi::access::Scope& scope)>& reader)
{
    return false;
}

inline bool provider::get_auth_secret_params([[maybe_unused]] const std::string& authid,
    [[maybe_unused]] std::string& secret_salt,
    [[maybe_unused]] unsigned int& secret_keylen,
    [[maybe_unused]] unsigned int& iterations)
{
    return false;
}

inline OFCondition provider::auth_by_signature([[maybe_unused]] const std::string& host_id,
    [[maybe_unused]] const std::string& client_id,
    [[maybe_unused]] const std::string& authid,
    [[maybe_unused]] std::string_view message,
    [[maybe_unused]] std::string_view signature,
    [[maybe_unused]] const std::function<void(somi::access::Credential&& credential)>& reader)
{
    return EC_NotYetImplemented;
}

inline OFCondition provider::auth_by_secret([[maybe_unused]] const std::string& host_id,
    [[maybe_unused]] const std::string& client_id,
    [[maybe_unused]] const std::string& authid,
    [[maybe_unused]] std::string_view secret,
    [[maybe_unused]] const std::function<void(somi::access::Credential&& credential)>& reader)
{
    return EC_NotYetImplemented;
}

inline OFCondition provider::auth_by_token([[maybe_unused]] const std::string& host_id,
    [[maybe_unused]] const std::string& access_token,
    [[maybe_unused]] const std::function<void(somi::access::Credential&& credential)>& reader)
{
    return EC_NotYetImplemented;
}

inline OFCondition provider::auth_get_supervisor_token([[maybe_unused]] std::string& token)
{
    return EC_NotYetImplemented;
}

inline OFCondition provider::auth_introspect([[maybe_unused]] const std::string& host_id,
    [[maybe_unused]] const std::string& client_id,
    [[maybe_unused]] const std::string& client_secret,
    [[maybe_unused]] const std::string& token,
    [[maybe_unused]] const std::string& token_type_hint,
    [[maybe_unused]] const std::function<void(somi::access::Credential&& credential)>& reader)
{
    return EC_NotYetImplemented;
}

}  // namespace auth
}  // namespace somi

#endif  // NSSOMI_AUTH_PROVIDER_H