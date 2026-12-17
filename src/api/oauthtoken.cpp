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

#include <somi/api/oauthtoken.h>
#include <somi/api/utils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/decode.h>
#include <somi/globals.h>
#include <somi/properties/library.h>
#include <somi/authman.h>
#include <somi/properties/man.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/logfactory.h>
#include <somi/properties/clientaccounttable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/groupaccesstable.h>
#include <somi/properties/index.h>
#include <somi/properties/oauthaccessentry.h>
#include <somi/properties/oauthaccesstable.h>
#include <somi/properties/useraccountentry.h>
#include <somi/properties/useraccounttable.h>
#include <somi/utils/utils.h>
#include <somi/webapi/webapi.h>
#include <algorithm>
#include <ctime>
#include <exception>
#include <functional>
#include <utility>
#include <vector>

#include "json/value.h"
#include "json/writer.h"

namespace somi
{
namespace api
{

using namespace std::literals;

SomiWebOAuthTokenHandler::SomiWebOAuthTokenHandler(somi::props::Persistence& persistence)
: m_scopes(somi::access::SCOPE_ANY)
, m_persistence(persistence)
{
}

SomiWebOAuthTokenHandler::~SomiWebOAuthTokenHandler()
{
}

void SomiWebOAuthTokenHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebOAuthTokenHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, [[maybe_unused]] int err_code, std::string detail)
{
    Json::Value j;

    j["error"] = text;
    if (detail.size())
    {
        j["error_description"] = detail;
        _somiVLOG_ERR("%d - %s [%s]", status_code, text.c_str(), detail.c_str());
    }
    else
    {
        _somiVLOG_ERR("%d - %s", status_code, text.c_str());
    }

    return rsp.reportErrorJson(status_code, j);
}

bool SomiWebOAuthTokenHandler::waPost(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string grant_type = req.param("grant_type");
    if (grant_type == "password")
    {
        // проверяем разрешение на доступ от системы защиты
        if (unsigned int block_timer = getAuthorisationManager()->blocked(req.remote_addr(), "userAccountTable"))
        {
            return reportError(rsp, 403, "invalid_request", 0, "blocked for " + std::to_string(block_timer) + " seconds");
        }

        std::string username = req.param("username");
        std::string password = req.param("password");
        std::string client_id = req.param("client_id");

        if (client_id.empty())
            return reportError(rsp, 400, "invalid_request", 0, "A required parameter \"client_id\" is missing");

        somi::props::OauthAccessEntry tokens;
        somi::access::Scopes scopes_;

        bool acc_found = false;
        bool acc_enabled = false;
        bool password_valid = false;
        bool required_change_password = false;

        std::time_t acc_prevLoginTime;
        somi::props::UserAccountTable::index_type acc_index;
        std::string acc_uid;

        m_persistence.get_userAccountTable().getByName(username,
            [&client_id,
                &username,
                &password,
                &required_change_password,
                &acc_found,
                &password_valid,
                &acc_enabled,
                &acc_prevLoginTime,
                &acc_index,
                &acc_uid,
                &tokens,
                &scopes_](const auto& index, const auto& entry)
            {
                acc_found = true;
                acc_index = index;
                acc_uid = entry.uid;
                if (entry.password == password)
                {
                    acc_enabled = entry.enabled;
                    acc_prevLoginTime = entry.lastSignIn;

                    password_valid = true;

                    required_change_password = entry.requireChangePassword;

                    tokens.client_id = client_id;
                    tokens.authUid = entry.uid;
                    tokens.auth_id = std::to_string(index);
                    tokens.auth_role = "user";
                    tokens.preferred_username = entry.name;

                    tokens.auth_name = username;
                    if (!entry.fullname.empty())
                        tokens.auth_name += '@' + entry.fullname;

                    tokens.auth_email = entry.email;
                    if (entry.locale != somi::props::UserAccountEntry::Locale::kDefault)
                        tokens.auth_locale = somi::props::UserAccountEntry::Locale_to_string_view(entry.locale);

                    // даем пользователю доступ до openid профиля
                    scopes_.assign(somi::access::Scope({ { "openid" } }, somi::access::Permission::Empty));
                    scopes_.assign(somi::access::Scope({ { "profile" } }, somi::access::Permission::Empty));
                    scopes_.assign(somi::access::Scope({ { "email" } }, somi::access::Permission::Empty));

                    // даем доступ до записи с данными пользователя
                    scopes_.assign(somi::access::Scope({ { "somi"s }, { "identity"s }, { "user"s }, { std::to_string(index) } },
                        entry.canEditOwnRecord ? somi::access::Permission::Write : somi::access::Permission::Read));
                }
            });

        if (!acc_found)
        {
            // сообщаем об атаке на таблицу пользователей
            auto block_time = getAuthorisationManager()->attacked(req.remote_addr(), "userAccountTable");

            std::string msg = "unknown user account name";

            if (block_time)
                msg += ", caller blocked for " + std::to_string(block_time) + " seconds";

            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username + "\" \"CREATE ACCESS TOKEN\" " + msg);

            return reportError(rsp, 400, "invalid_request", 0, "The provided credentials are invalid, expired or disabled");
        }

        if (!password_valid)
        {
            // сообщаем об атаке на таблицу пользователей
            auto block_time = getAuthorisationManager()->attacked(req.remote_addr(), "userAccountTable");

            std::string msg = "incorrect password";

            if (block_time)
                msg += ", caller blocked for " + std::to_string(block_time) + " seconds";

            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username + "\" \"CREATE ACCESS TOKEN\" " + msg);

            return reportError(rsp, 400, "invalid_request", 0, "The provided credentials are invalid, expired or disabled");
        }

        if (!acc_enabled)
        {
            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username
                + "\" \"CREATE ACCESS TOKEN\" disabled account");
            return reportError(rsp, 400, "invalid_request", 0, "The provided credentials are invalid, expired or disabled");
        }

        if (!required_change_password)
        {
            m_persistence.get_groupAccessTable().getEach(
                [&acc_uid, &scopes_]([[maybe_unused]] const auto& index, const auto& entry) -> bool
                {
                    if (!entry.enabled)
                        return true;

                    if (std::any_of(entry.members.cbegin(),
                            entry.members.cend(),
                            [&acc_uid](const auto& m)
                            {
                                return m == acc_uid;
                            }))
                    {
                        scopes_.assign(entry.roles);
                    }
                    return true;
                });
        }
        else
        {
            // указываем окружению что требуется запустить приложение смены пароля пользователя
            scopes_.assign(somi::access::Scope({ { "somi", "app", "change_password" } }, somi::access::Permission::Empty));

            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username
                + "\" \"CREATE ACCESS TOKEN\" group permissions are not assigned because user is required to change password");
        }

        unsigned int access_token_expires_in = getAuthorisationManager()->accessTokenExpiresIn(client_id);
        unsigned int refresh_token_expires_in = getAuthorisationManager()->refreshTokenExpiresIn(client_id);

        tokens.issuer = "somi";

        tokens.client_id = client_id;
        tokens.auth_role = "user";
        tokens.auth_addr = req.remote_addr();

        tokens.access_token = getAuthorisationManager()->make_token();
        tokens.issued = std::time(nullptr);
        tokens.expires = tokens.issued + access_token_expires_in;

        tokens.refresh_token = getAuthorisationManager()->make_token();
        tokens.rt_issued = std::time(nullptr);
        tokens.rt_expires = tokens.issued + refresh_token_expires_in;

        tokens.scopes = std::move(scopes_.list());

        if (m_persistence.get_oauthAccessTable()
                .add(
                    [&tokens]([[maybe_unused]] const auto& index, auto& entry, auto& creator) -> OFCondition
                    {
                        entry = tokens;
                        creator = "somi";
                        return EC_Normal;
                    })
                .bad())
        {
            std::string detail = "failed to issue tokens for index " + std::to_string(acc_index);

            _somiLOG_ERR(
                "\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username + "\" \"CREATE ACCESS TOKEN\" " + detail);

            return reportError(rsp, 400, "internal_error", 0, detail);
        }

        std::time_t acc_curLoginTime;

        if (m_persistence.get_userAccountTable()
                .update(acc_index,
                    [&acc_curLoginTime]([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
                    {
                        acc_curLoginTime = std::time(nullptr);
                        entry.lastSignIn = acc_curLoginTime;
                        using EntryType = std::remove_cvref_t<decltype(entry)>;
                        change_mask.set(EntryType::FieldIndex::LastSignIn);
                        return true;
                    })
                .bad())
        {
            _somiLOG_ERR("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username
                + "\" \"CREATE ACCESS TOKEN\" failed to update userAccountTable for index " + std::to_string(acc_index));
        }

        Json::Value answer;

        try
        {
            answer["access_token"] = tokens.access_token;
            answer["token_type"] = "Bearer";
            // answer["issued_token_type"] = "urn:ietf:params:oauth:token-type:access_token";
            answer["expires_in"] = access_token_expires_in;
            answer["refresh_token"] = tokens.refresh_token;
            answer["refresh_token_expires_in"] = refresh_token_expires_in;
            answer["scope"] = somi::access::to_string(tokens.scopes);

            {
                // уведомляем аудитора о факте создания новых токенов доступа
                std::string msg;

                Json::StreamWriterBuilder builder;
                builder.settings_["emitUTF8"] = true;
                msg = Json::writeString(builder, answer);

                audit(
                    "\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username + "\" \"CREATE ACCESS TOKEN\" " + msg);
            }
        }
        catch (const std::exception& e)
        {
            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + username
                + "\" \"CREATE ACCESS TOKEN\" internal error");
            return rsp.reportInternalError();
        }

        rsp.status_code(200);
        return rsp.replyJson(answer);
    }
    else if (grant_type == "refresh_token"sv)
    {
        // клиент желает обновить токен доступа

        std::string refresh_token = req.param("refresh_token");
        std::string client_id = req.param("client_id");
        Json::Value answer;
        OFCondition cond = getAuthorisationManager()->auth_refresh_token(req.remote_addr(),
            client_id,
            refresh_token,
            [&answer](const auto& access_token_,
                auto access_token_expires_in_,
                const auto& refresh_token_,
                auto refresh_token_expires_in_,
                const auto& scopes_)
            {
                answer["access_token"] = access_token_;
                answer["token_type"] = "Bearer";
                answer["expires_in"] = access_token_expires_in_;
                answer["refresh_token"] = refresh_token_;
                answer["refresh_token_expires_in"] = refresh_token_expires_in_;
                answer["scope"] = std::string(scopes_);
            });

        if (cond.bad())
        {
            return reportError(rsp, 400, "invalid_request", 0, cond.text());
        }

        try
        {
            // уведомляем аудитора о факте обновления токенов доступа
            std::string msg;

            Json::StreamWriterBuilder builder;
            builder.settings_["emitUTF8"] = true;
            msg = Json::writeString(builder, answer);

            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + refresh_token + "\" \"REFRESH TOKEN\" " + msg);
        }
        catch (const std::exception& e)
        {
            audit("\"" + req.remote_addr() + "\" \"" + client_id + "\" \"" + refresh_token
                + "\" \"REFRESH TOKEN\" internal error");
            return rsp.reportInternalError();
        }

        rsp.status_code(200);
        return rsp.replyJson(answer);
    }
    else if (grant_type == "client_credentials"sv)
    {
        std::string client_id = req.param("client_id");
        std::string client_secret = req.param("client_secret");

        if (client_id.empty())
        {
            // пытаемся получить из заголовка Authorization
            std::string auth = req.header("Authorization"s);
            if (auth.length())
            {
                if (auth.substr(0, 6) == "Basic "sv)
                {
                    const std::string basic_auth = auth.substr(6);
                    try
                    {
                        std::string auth_req_data = Base64Decode(basic_auth);
                        auto basic_auth_params = somi::strutil::split_sv(auth_req_data, ":");
                        if (basic_auth_params.size() == 2)
                        {
                            client_id = basic_auth_params[0];
                            client_secret = basic_auth_params[1];
                        }
                    }
                    catch (const std::exception& e)
                    {
                    }
                }
            }
        }

        if (client_id.empty())
        {
            if (debugLevelVerbosity())
            {
                _somiVLOG_DEBUG("oauth2::client_credentials %s", req.info().c_str());
            }
            return reportError(rsp, 400, "invalid_request", 0, "A required parameter \"client_id\" is missing");
        }

        Json::Value answer;
        OFCondition cond = getAuthorisationManager()->auth_by_secret(req.remote_addr(),
            client_id,
            client_id,
            client_secret,
            [&answer](somi::access::Credential&& credential_)
            {
                answer["access_token"] = credential_.get_access_token();
                answer["token_type"] = "Bearer";
                // answer["issued_token_type"] = "urn:ietf:params:oauth:token-type:access_token";
                answer["expires_in"] = credential_.get_access_token_expires_in();
                answer["refresh_token"] = credential_.get_refresh_token();
                answer["refresh_token_expires_in"] = credential_.get_refresh_token_expires_in();
                answer["scope"] = std::string{ credential_.scopes() };
            });

        if (cond.bad())
        {
            return reportError(rsp, 400, "invalid_request", 0, cond.text());
        }
        rsp.status_code(200);
        return rsp.replyJson(answer);
    }
    else if (grant_type == "authorization_code"sv) {}

    if (grant_type.empty())
    {
        return reportError(rsp, 400, "invalid_request", 0, "A required parameter \"grant_type\" is missing");
    }

    return reportError(rsp, 400, "invalid_request");
}

SomiWebOAuthIntrospectHandler::SomiWebOAuthIntrospectHandler(somi::props::Persistence& persistence)
: m_scopes(somi::access::SCOPE_ANY)
, m_persistence(persistence)
{
}

SomiWebOAuthIntrospectHandler::~SomiWebOAuthIntrospectHandler()
{
}

void SomiWebOAuthIntrospectHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebOAuthIntrospectHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, [[maybe_unused]] int err_code, std::string detail)
{
    Json::Value j;

    j["error"] = text;
    if (detail.size())
    {
        j["error_description"] = detail;
        _somiVLOG_ERR("%d - %s [%s]", status_code, text.c_str(), detail.c_str());
    }
    else
    {
        _somiVLOG_ERR("%d - %s", status_code, text.c_str());
    }

    return rsp.reportErrorJson(status_code, j);
}

bool SomiWebOAuthIntrospectHandler::waPost(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string token = req.param("token");
    std::string token_type_hint = req.param("token_type_hint");

    std::string client_id = req.param("client_id");
    std::string client_secret = req.param("client_secret");

    if (client_id.empty())
    {
        // пытаемся получить из заголовка Authorization
        std::string auth = req.header("Authorization"s);
        if (auth.length())
        {
            if (auth.substr(0, 6) == "Basic "sv)
            {
                const std::string basic_auth = auth.substr(6);
                try
                {
                    std::string auth_req_data = Base64Decode(basic_auth);
                    auto basic_auth_params = somi::strutil::split_sv(auth_req_data, ":");
                    if (basic_auth_params.size() == 2)
                    {
                        client_id = basic_auth_params[0];
                        client_secret = basic_auth_params[1];
                    }
                }
                catch (const std::exception& e)
                {
                }
            }
        }
    }

    if (client_id.empty())
    {
        if (debugLevelVerbosity())
        {
            _somiVLOG_DEBUG("oauth2::client_credentials %s", req.info().c_str());
        }
        return reportError(rsp, 400, "invalid_request", 0, "A required parameter \"client_id\" is missing");
    }

    Json::Value answer;
    answer["active"] = false;
    OFCondition cond = getAuthorisationManager()->auth_introspect(req.remote_addr(),
        client_id,
        client_secret,
        token,
        token_type_hint,
        [&answer](somi::access::Credential&& credential_)
        {
            if (!credential_.valid())
                return;

            answer["active"] = true;
            answer["scope"] = std::string{ credential_.scopes() };
            answer["client_id"] = credential_.get_client_id();
            answer["username"] = credential_.get_auth_name();
            answer["token_type"] = "Bearer";
            answer["exp"] = credential_.get_access_token_issued_at() + credential_.get_access_token_expires_in();
            answer["iat"] = credential_.get_access_token_issued_at();
            answer["sub"] = credential_.get_auth_uid();
            // answer["aud"] = ;
        });

    if (cond.bad())
    {
        return reportError(rsp, 400, "invalid_request", 0, cond.text());
    }

    rsp.status_code(200);
    return rsp.replyJson(answer);
}

}
}