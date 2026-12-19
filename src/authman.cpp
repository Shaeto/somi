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

#include <somi/authman.h>
#include <somi/config2.h>
#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/safety.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/crypto/hmac.h>
#include <somi/crypto/random.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/auth/urn.h>
#include <somi/auth/scopes.h>
#include <somi/auth/access.h>
#include <somi/auth/error.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/parallel/worker.h>
#include <somi/properties/clientaccounttable.h>
#include <somi/properties/entities.h>
#include <somi/properties/groupaccesstable.h>
#include <somi/properties/index.h>
#include <somi/properties/oauthaccesstable.h>
#include <somi/properties/scalars.h>
#include <somi/properties/useraccounttable.h>
#include <chrono>
#include <algorithm>
#include <ctime>
#include <list>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace somi
{

namespace access
{

// класс обслуживания временной записи токенов доступа обеспечивающих авторизацию собственных инструментов СОМИ
class SupervisorTokens : public somi::EphemeralTableEntry<somi::props::OauthAccessTable>
{
public:
    // @param valid_time число время действительности токенов в секундах, по прошествии этого времени метод is_invalid()
    // гарантированно вернёт true
    // @param life_time число время жизни токенов испоьзуется при заполнении структуры таблицы в полях дат экспирации
    SupervisorTokens(unsigned int valid_time,
        unsigned int life_time,
        const std::string& access_token,
        const std::string& refresh_token,
        somi::props::OauthAccessTable& table)
    : somi::EphemeralTableEntry<somi::props::OauthAccessTable>(table,
          [&life_time, &access_token, &refresh_token](auto& entry)
          {
              // меньше 5 минут не может быть
              life_time = std::max(300u, life_time);
              entry.issuer = "somi"sv;

              entry.client_id = "somi"sv;
              entry.authUid = "00000000-0000-0000-0000-000000000000"sv;
              entry.auth_id = "0"sv;
              entry.auth_role = "supervisor"sv;
              entry.auth_name = "somi"sv;
              entry.auth_addr = "127.0.0.1"sv;

              entry.access_token = access_token;
              entry.issued = std::time(nullptr);
              entry.expires = entry.issued + life_time;

              entry.refresh_token = refresh_token;
              entry.rt_issued = entry.issued;
              entry.rt_expires = entry.rt_issued + life_time;

              // выдаём максимальные права на весь функционал СОМИ
              somi::access::Scopes scopes;
              scopes.assign(somi::access::Scope{
                  std::vector<std::string>{ std::string{ somi::access::scope::all } }, somi::access::Permission::Write });
              entry.scopes = scopes.list();

              std::string file_name = getDBPath() + "access_token";
              std::filebuf fb;
              if (fb.open(file_name, std::ios::out))
              {
                  fb.sputn(entry.access_token.data(), static_cast<std::streamsize>(entry.access_token.size()));
                  fb.close();
              }
              else
                  throw std::runtime_error("unable to open " + file_name);

              somiVLOG_AUDIT(
                  "CREATED supervisor access token [%s/%s/%s], refresh token [%s/%s/%s] scopes {%s}, auth id [%s/%s], auth address [%s], for SOMI administration tools",
                  entry.access_token.c_str(),
                  epoch2localtime_str(entry.issued).c_str(),
                  epoch2localtime_str(entry.expires).c_str(),
                  entry.refresh_token.c_str(),
                  epoch2localtime_str(entry.rt_issued).c_str(),
                  epoch2localtime_str(entry.rt_expires).c_str(),
                  somi::access::to_string(entry.scopes).c_str(),
                  entry.auth_id.c_str(),
                  entry.auth_name.c_str(),
                  entry.auth_addr.c_str());
          })
    , m_access_token(access_token)
    {
        // время валидности не может быть < 30 секунд
        m_valid_time = std::max(30u, valid_time);
        m_issued = std::time(nullptr);
    }

    bool is_invalid() const
    {
        return std::time(nullptr) >= (m_issued + m_valid_time);
    }

    const std::string& access_token() const
    {
        return m_access_token;
    }

private:
    // время действительности токенов в секундах
    unsigned int m_valid_time;
    // дата/время генерации токенов
    std::time_t m_issued;
    // копия токена доступа
    std::string m_access_token;
};

AuthorisationManager::AuthorisationManager(somi::props::TableEntity<somi::props::OauthAccessTable>& table)
: TableManager<somi::props::TableEntity<somi::props::OauthAccessTable>>(table)
, somi::parallel::worker(0)
, somi::parallel::waiting(500)
, SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG)
, m_brute_force_protection(std::make_unique<somi::net::BrutForceProtection>(10, 100, 60))
, m_supervisor_tokens_invalid(true)
{
}

AuthorisationManager::~AuthorisationManager()
{
}

std::string AuthorisationManager::make_token(unsigned int len)
{
    std::string str;
    somi::crypto::Random::generate_base64u(len, str);
    return str;
}

void AuthorisationManager::invalidate_supervisor_tokens(const somi::props::OauthAccessTable::index_type& index)
{
    {
        std::unique_lock locker(m_supervisor_tokens_mtx);

        // проверяем что недоверие возникло к существующей записи
        if (m_supervisor_tokens != nullptr && m_supervisor_tokens->index() == index)
        {
            // инициируем перевыпуск токенов
            m_supervisor_tokens_invalid = true;
        }
    }
    wakeup();
}

void AuthorisationManager::check_supervisor_tokens()
{
    std::unique_lock locker(m_supervisor_tokens_mtx);

    if (m_supervisor_tokens_invalid || m_supervisor_tokens == nullptr || m_supervisor_tokens->is_invalid())
    {
        // создаём административные токены
        try
        {
            m_supervisor_tokens = std::make_unique<SupervisorTokens>(somi::config::supervisor_tokens_valid_time,
                somi::config::supervisor_tokens_life_time,
                make_token(),
                make_token(),
                m_table);
        }
        catch (const std::exception& e)
        {
            _somiVLOG_AUDIT("failed to create admin tokens: %s", e.what());
        }
        m_supervisor_tokens_invalid = false;
    }
}

void AuthorisationManager::run()
{
    {
        using namespace somi::props;

        // следим за событием создания нового токена доступа
        // возможно это перебор что ограничение накладывается по каждому событию
        // и можно было бы ограничиться периодической проверкой в основном цикле но пока так
        m_table.addEventListener(TableEntity<OauthAccessTable>::EventType::kAdd,
            "AuthManTokens::Add",
            [this]([[maybe_unused]] auto event,
                [[maybe_unused]] const auto& index,
                const auto& entry,
                [[maybe_unused]] const auto& change_mask,
                [[maybe_unused]] const auto& entry_meta)
            {
                // ставим ограничение на количество активных токенов группируя по адресу клиента и идентификатору
                // это защита от переполнения таблицы токенов

                unsigned int limit = getAccessTokenMaxNumberPerClientAddress();

                std::vector<std::pair<somi::props::OauthAccessTable::index_type, std::time_t>> tokens;

                // непонятно зачем эта глупость, придаёт вид оптимизации расходов
                // заменить на что-то более математически оправданное
                tokens.reserve(limit);

                // первый раз проходим в режиме чтения и проверяем есть ли проблема
                m_table.getEach(
                    [&auth_addr = entry.auth_addr, &auth_id = entry.auth_id, &tokens](
                        const auto& index_, const auto& entry_) -> bool
                    {
                        if (entry_.auth_addr == auth_addr && entry_.auth_id == auth_id)
                        {
                            tokens.emplace_back(index_, entry_.issued);
                        }
                        return true;
                    });

                size_t size = tokens.size();
                if (size > limit)
                {
                    // проблема есть нужно решать
                    // 1. сортируем токены по времени их выдаче
                    // 2. удаляем токены по старшенству до установленного лимита

                    std::sort(tokens.begin(),
                        tokens.end(),
                        [](const auto& a, const auto& b)
                        {
                            return a.second < b.second;
                        });

                    for (unsigned int i = 0; i < (size - limit); i++)
                    {
                        m_table.remove(tokens[i].first,
                            [limit]([[maybe_unused]] const auto& index_, const auto& entry_)
                            {
                                somiVLOG_AUDIT(
                                    "REMOVED access token [%s/%s], refresh token [%s/%s] scopes {%s}, auth id [%s/%s], auth role [%s], auth address [%s], due to exceeding the entry limit (%u)",
                                    entry_.access_token.c_str(),
                                    epoch2localtime_str(entry_.issued).c_str(),
                                    entry_.refresh_token.c_str(),
                                    epoch2localtime_str(entry_.rt_issued).c_str(),
                                    somi::access::to_string(entry_.scopes).c_str(),
                                    entry_.auth_id.c_str(),
                                    entry_.auth_name.c_str(),
                                    entry_.auth_role.c_str(),
                                    entry_.auth_addr.c_str(),
                                    limit);
                            });
                    }
                }
            });

        m_table.addEventListener(TableEntity<OauthAccessTable>::EventType::kRemove,
            "AuthManTokens::Remove",
            [this]([[maybe_unused]] auto event,
                const auto& index,
                const auto& entry,
                [[maybe_unused]] const auto& change_mask,
                [[maybe_unused]] const auto& entry_meta)
            {
                if (entry.auth_role == "supervisor"sv)
                {
                    // удаляется токен суперадминистратора, уведомляем
                    invalidate_supervisor_tokens(index);
                }
            });

        // следим за событиями об удалении пользователей
        getPropertiesManager()->persistence().get_userAccountTable().addEventListener(
            TableEntity<UserAccountTable>::EventType::kRemove,
            "AuthManUsers",
            []([[maybe_unused]] auto event,
                const auto& index,
                const auto& entry,
                [[maybe_unused]] const auto& change_mask,
                [[maybe_unused]] const auto& entry_meta)
            {
                // при удалении пользователя нужно убрать его из всех групп
                std::list<std::string> groups;
                auto num = getPropertiesManager()->persistence().get_groupAccessTable().updateEach(
                    [&uid = entry.uid, &groups]([[maybe_unused]] const auto& index_, auto& entry_, auto& change_mask_)
                    {
                        bool removed = false;
                        auto it = entry_.members.begin();
                        while (it != entry_.members.end())
                        {
                            if (*it == uid)
                            {
                                it = entry_.members.erase(it);
                                groups.push_back(entry_.name);
                                removed = true;
                            }
                            else
                                it++;
                        }
                        if (removed)
                        {
                            using EntryType = std::remove_cvref_t<decltype(entry_)>;
                            change_mask_.set(EntryType::FieldIndex::Members);
                        }
                        return removed;
                    });

                if (num)
                {
                    somiVLOG_AUDIT("REMOVED user id=%s, uid=%s, username=%s, name=%s from %u groups [%s]",
                        std::to_string(index).c_str(),
                        entry.uid.c_str(),
                        entry.name.c_str(),
                        entry.fullname.c_str(),
                        static_cast<unsigned int>(num),
                        somi::strutil::join(", ", groups).c_str());
                }
            });

        // следим за событиями об удалении oauth клиентов
        getPropertiesManager()->persistence().get_clientAccountTable().addEventListener(
            TableEntity<ClientAccountTable>::EventType::kRemove,
            "AuthManUsers",
            []([[maybe_unused]] auto event,
                const auto& index,
                const auto& entry,
                [[maybe_unused]] const auto& change_mask,
                [[maybe_unused]] const auto& entry_meta)
            {
                // при удалении клиента нужно убрать его из всех групп
                std::list<std::string> groups;
                auto num = getPropertiesManager()->persistence().get_groupAccessTable().updateEach(
                    [&uid = entry.uid, &groups]([[maybe_unused]] const auto& index_, auto& entry_, auto& change_mask_)
                    {
                        bool removed = false;
                        auto it = entry_.members.begin();
                        while (it != entry_.members.end())
                        {
                            if (*it == uid)
                            {
                                it = entry_.members.erase(it);
                                groups.push_back(entry_.name);
                                removed = true;
                            }
                            else
                                it++;
                        }
                        if (removed)
                        {
                            using EntryType = std::remove_cvref_t<decltype(entry_)>;
                            change_mask_.set(EntryType::FieldIndex::Members);
                        }
                        return removed;
                    });

                if (num)
                {
                    somiVLOG_AUDIT("REMOVED client id=%s, auth_id=%s, uid=%s from %u groups [%s]",
                        std::string(index).c_str(),
                        entry.id.c_str(),
                        entry.uid.c_str(),
                        static_cast<unsigned int>(num),
                        somi::strutil::join(", ", groups).c_str());
                }
            });
    }

    check_supervisor_tokens();

    // каждые 30 секунд будем проверять и удалять устаревшие записи
    uint64_t time_to_check_expired_tokens = getUpTimeSeconds() + 30;

    // каждые 60 секунд будем проверять достоверность ключа суперадминистратора
    uint64_t time_to_check_supervisor_tokens = getUpTimeSeconds() + 60;

    while (!cancelled())
    {
        somi::parallel::waiting::wait();

        uint64_t t = getUpTimeSeconds();

        if (m_supervisor_tokens_invalid || time_to_check_supervisor_tokens < t)
        {
            time_to_check_supervisor_tokens = t + 60;

            check_supervisor_tokens();
        }

        if (time_to_check_expired_tokens < t)
        {
            time_to_check_expired_tokens = t + 30;

            std::vector<somi::props::OauthAccessTable::index_type> tokens;

            std::time_t now = std::time(nullptr);

            // ищем устаревшие записи требующие удаления
            m_table.getEach(
                [&tokens, now](const auto& index, const auto& entry) -> bool
                {
                    if (entry.rt_expires < now)
                    {
                        tokens.push_back(index);
                    }
                    return true;
                });

            // удаляем записи
            size_t size = tokens.size();
            for (size_t i = 0; i < size; i++)
            {
                m_table.remove(tokens[i],
                    []([[maybe_unused]] const auto& index, const auto& entry)
                    {
                        somiVLOG_AUDIT(
                            "REMOVED access token [%s/%s], refresh token [%s/%s] scopes {%s}, auth id [%s/%s], auth role [%s], auth address [%s], due to expiration (%s)",
                            entry.access_token.c_str(),
                            epoch2localtime_str(entry.issued).c_str(),
                            entry.refresh_token.c_str(),
                            epoch2localtime_str(entry.rt_issued).c_str(),
                            somi::access::to_string(entry.scopes).c_str(),
                            entry.auth_id.c_str(),
                            entry.auth_name.c_str(),
                            entry.auth_role.c_str(),
                            entry.auth_addr.c_str(),
                            epoch2localtime_str(entry.rt_expires).c_str());
                    });
            }
        }
    }
    _somiLOG_WARN("Stopping authorisation manager");

    // удаляем всех наших слушателей событий от свойств конфигурации
    {
        using namespace somi::props;

        m_table.removeEventListener(TableEntity<OauthAccessTable>::EventType::kAny, "AuthManTokens::Add");
        m_table.removeEventListener(TableEntity<OauthAccessTable>::EventType::kAny, "AuthManTokens::Remove");

        getPropertiesManager()->persistence().get_userAccountTable().removeEventListener(
            TableEntity<UserAccountTable>::EventType::kAny, "AuthManUsers");

        getPropertiesManager()->persistence().get_clientAccountTable().removeEventListener(
            TableEntity<ClientAccountTable>::EventType::kAny, "AuthManUsers");
    }

    // удаляем административные токены
    m_supervisor_tokens.reset();
}

unsigned int AuthorisationManager::blocked(std::string_view host_id, std::string_view resource)
{
    return m_brute_force_protection->blocked(host_id, resource);
}

unsigned int AuthorisationManager::attacked(std::string_view host_id, std::string_view resource)
{
    unsigned int r = m_brute_force_protection->attacked(host_id, resource);
    if (r)
    {
        somiVLOG_AUDIT("A rule has been created to block client requests from host %.*s for %u seconds.",
            static_cast<int>(host_id.length()),
            host_id.data(),
            r);
    }
    return r;
}

bool AuthorisationManager::findAccessTokenEntry(const std::string& access_token,
    const std::function<void(const somi::props::OauthAccessTable::index_type& index,
        const somi::props::OauthAccessTable::entry_type& entry)>& reader) const
{
    OFCondition cond = m_table.getByAccessToken(access_token, reader);
    return cond.good() && cond != EC_PropEntryNotFound;
}

unsigned int AuthorisationManager::accessTokenExpiresIn([[maybe_unused]] std::string_view client_id) const
{
    // нужна таблица клиентов
    return 3600;
}

unsigned int AuthorisationManager::refreshTokenExpiresIn([[maybe_unused]] std::string_view client_id) const
{
    // нужна таблица клиентов
    return 24 * 3600;
}

size_t AuthorisationManager::getAccessTokenCount() const
{
    return m_table.size();
}

unsigned int AuthorisationManager::getAccessTokenMaxNumberPerClientAddress() const
{
    return getPropertiesManager()->persistence().get_authTokensPerClientAddressLimit().get().authTokensPerClientAddressLimit;
}

bool AuthorisationManager::get_auth_scope(
    std::string_view urn, const std::function<void(std::string_view urn, const somi::access::Scope& scope)>& reader)
{
    if (urn.starts_with(somi::auth::urn::WampTopic))
    {
        const auto& scope = somi::access::topic_to_scope(urn.substr(somi::auth::urn::WampTopic.length()));
        if (reader)
        {
            reader(urn, scope);
        }
        _somiVLOG_DEBUG(
            "auth scope for [%.*s] = [%s]", static_cast<int>(urn.length()), urn.data(), std::string{ scope }.c_str());
        return true;
    }
    return false;
}

bool AuthorisationManager::get_auth_secret_params(
    const std::string& authid, std::string& secret_salt, unsigned int& secret_keylen, unsigned int& iterations)
{
    // ищем идентификатор сущности в двух таблицах - clientAccountTable, userAccountTable
    std::optional<std::string> auth_uid;
    getPropertiesManager()->persistence().get_clientAccountTable().getById(authid,
        [&auth_uid, &secret_salt, &secret_keylen, &iterations]([[maybe_unused]] const auto& index, const auto& entry)
        {
            if (!entry.enabled)
                return;
            auth_uid = entry.uid;
            secret_salt = entry.secret.get_salt();
            secret_keylen = entry.secret.get_keylen();
            iterations = entry.secret.get_iterations();
        });

    if (!auth_uid.has_value())
    {
        getPropertiesManager()->persistence().get_userAccountTable().getByName(authid,
            [&auth_uid, &secret_salt, &secret_keylen, &iterations]([[maybe_unused]] const auto& index, const auto& entry)
            {
                if (!entry.enabled)
                    return;
                auth_uid = entry.uid;
                secret_salt = entry.password.get_salt();
                secret_keylen = entry.password.get_keylen();
                iterations = entry.password.get_iterations();
            });
    }

    if (!auth_uid.has_value())
        return false;

    return true;
}

OFCondition AuthorisationManager::auth_by_signature(const std::string& host_id,
    const std::string& client_id,
    const std::string& authid,
    std::string_view message,
    std::string_view signature,
    const std::function<void(somi::access::Credential&& credential)>& reader)
{
    if (authid.empty() || message.empty() || signature.empty())
        return EC_AuthMissingParameter;

    // проверяем разрешение на доступ от системы защиты
    if (!host_id.empty())
    {
        unsigned int block_timer = blocked(host_id, "userAccountTable");
        if (block_timer)
            return makeOFCondition(OFM_somiauth,
                EAuth_AuthorizationInvalid,
                OF_error,
                ("blocked for " + std::to_string(block_timer) + " seconds").c_str());
    }

    // идентификатор авторизованной сущности
    std::optional<std::string> signed_uid;
    std::string authname;
    std::optional<somi::props::ClientAccountTable::index_type> client_index;
    std::optional<somi::props::UserAccountTable::index_type> user_index;

    getPropertiesManager()->persistence().get_clientAccountTable().getById(authid,
        [this, &host_id, &signed_uid, &authname, &client_index, message, signature](const auto& index, const auto& entry)
        {
            client_index = index;
            if (!entry.enabled)
                return;
            // итоговый секретный ключ обязан быть закодирован в виде base64
            std::string key = entry.secret.key_base64();
            // вычисляем подпись для сообщения
            somi::crypto::HmacSHA256 hmac(key, message);
            // берём подпись закодированную в виде base64
            std::string valid_signature = hmac.digest_base64();
            if (valid_signature == signature)
            {
                signed_uid = entry.uid;
                authname = entry.id;
            }
            else
            {
                attacked(host_id, "userAccountTable");
            }
        });

    if (client_index.has_value() && !signed_uid.has_value())
    {
        // клиента нашли но он либо отключен либо подпись не подтвердилась
        _somiVLOG_DEBUG("Reject client authentication for [%s] from [%s]", authid.c_str(), host_id.c_str());
        return EC_AuthorizationInvalid;
    }

    if (!signed_uid.has_value())
    {
        if (getPropertiesManager()->persistence().get_userAccountTable().getByName(authid,
                [this, &host_id, &signed_uid, &authname, &user_index, message, signature](const auto& index, const auto& entry)
                {
                    user_index = index;
                    if (!entry.enabled)
                        return;
                    // итоговый секретный ключ обязан быть закодирован в виде base64
                    std::string key = entry.password.key_base64();
                    // вычисляем подпись для сообщения
                    somi::crypto::HmacSHA256 hmac(key, message);
                    // берём подпись закодированную в виде base64
                    std::string valid_signature = hmac.digest_base64();
                    if (valid_signature == signature)
                    {
                        signed_uid = entry.uid;
                        authname = entry.name;
                    }
                    else
                    {
                        attacked(host_id, "userAccountTable");
                    }
                })
            == EC_PropEntryNotFound)
        {
            attacked(host_id, "userAccountTable");
        }
    }

    // подтвердили подпись клиента или пользователя?
    if (!signed_uid.has_value() || (!client_index.has_value() && !user_index.has_value()))
    {
        _somiVLOG_DEBUG("Reject user authentication for [%s] from [%s]", authid.c_str(), host_id.c_str());
        return EC_AuthorizationInvalid;
    }

    // итак, подпись подтверждена, идентификатор сущности известен
    // подготавливаем запись для таблицы токенов доступа
    somi::props::OauthAccessEntry tokens;
    somi::access::Scopes scopes_;

    tokens.issuer = "somi";

    tokens.client_id = client_id;
    tokens.authUid = signed_uid.value();
    if (client_index.has_value())
    {
        tokens.auth_id = std::to_string(client_index.value());
        tokens.auth_role = "client";
    }
    else
    {
        tokens.auth_id = std::to_string(user_index.value());
        tokens.auth_role = "user";
    }
    tokens.auth_name = authname;
    tokens.auth_addr = host_id;

    unsigned int access_token_expires_in = accessTokenExpiresIn(client_id);
    unsigned int refresh_token_expires_in = refreshTokenExpiresIn(client_id);
    tokens.access_token = make_token();
    tokens.issued = std::time(nullptr);
    tokens.expires = tokens.issued + access_token_expires_in;

    tokens.refresh_token = make_token();
    tokens.rt_issued = std::time(nullptr);
    tokens.rt_expires = tokens.issued + refresh_token_expires_in;

    // проходим по таблице определяющей наборы прав сущностей и запоминаем подходящие
    getPropertiesManager()->persistence().get_groupAccessTable().getEach(
        [&signed_uid, &scopes_]([[maybe_unused]] const auto& index, const auto& entry) -> bool
        {
            if (!entry.enabled)
                return true;

            if (std::any_of(entry.members.cbegin(),
                    entry.members.cend(),
                    [&signed_uid](const auto& m)
                    {
                        return m == signed_uid.value();
                    }))
            {
                // копируем из группы доступные области авторизации
                scopes_.assign(entry.roles);
            }
            return true;
        });
    tokens.scopes = scopes_.list();

    // создаём токен доступа
    OFCondition cond = m_table.add(
        [&tokens]([[maybe_unused]] const auto& index, auto& entry, auto& creator) -> OFCondition
        {
            entry = tokens;
            creator = "somi";
            return EC_Normal;
        });

    if (cond.bad())
    {
        std::string detail = "failed to issue tokens for " + authid;
        _somiVLOG_ERR("\"%s\" \"%s\" \"CREATE ACCESS TOKEN\" %s", host_id.c_str(), authid.c_str(), detail.c_str());
        return makeOFCondition(OFM_somiauth, EAuth_AuthorizationInvalid, OF_error, detail.c_str());
    }

    if (reader)
    {
        somi::access::Credential c{ true, client_id, signed_uid.value(), authid, tokens.auth_role, scopes_ };
        c.set_auth_name(tokens.auth_name);
        c.set_access_token(tokens.access_token, tokens.issued, access_token_expires_in);
        c.set_refresh_token(tokens.refresh_token, tokens.rt_issued, refresh_token_expires_in);
        reader(std::move(c));
    }

    somiVLOG_AUDIT(
        "CREATED access token [%s/%s/%s], refresh token [%s/%s/%s] scopes {%s}, auth id [%s], auth role [%s], auth address [%s] was created by message digest",
        tokens.access_token.c_str(),
        epoch2localtime_str(tokens.issued).c_str(),
        epoch2localtime_str(tokens.expires).c_str(),
        tokens.refresh_token.c_str(),
        epoch2localtime_str(tokens.rt_issued).c_str(),
        epoch2localtime_str(tokens.rt_expires).c_str(),
        somi::access::to_string(tokens.scopes).c_str(),
        tokens.auth_id.c_str(),
        tokens.auth_role.c_str(),
        tokens.auth_addr.c_str());

    // обновляем время последней успешной аутентификации
    if (client_index.has_value())
    {
        if (getPropertiesManager()
                ->persistence()
                .get_clientAccountTable()
                .update(client_index.value(),
                    []([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
                    {
                        auto acc_curLoginTime = std::time(nullptr);
                        entry.lastSignIn = acc_curLoginTime;
                        using EntryType = std::remove_cvref_t<decltype(entry)>;
                        change_mask.set(EntryType::FieldIndex::LastSignIn);
                        return true;
                    })
                .bad())
        {
            _somiLOG_ERR("\"" + host_id + "\" \"" + authid
                + "\" \"client\" \"CREATE ACCESS TOKEN\" failed to update clientAccountTable for index "
                + std::string(client_index.value()));
        }
    }
    else if (user_index.has_value())
    {
        if (getPropertiesManager()
                ->persistence()
                .get_userAccountTable()
                .update(user_index.value(),
                    []([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
                    {
                        auto acc_curLoginTime = std::time(nullptr);
                        entry.lastSignIn = acc_curLoginTime;
                        using EntryType = std::remove_cvref_t<decltype(entry)>;
                        change_mask.set(EntryType::FieldIndex::LastSignIn);
                        return true;
                    })
                .bad())
        {
            _somiLOG_ERR("\"" + host_id + "\" \"" + authid
                + "\" \"user\" \"CREATE ACCESS TOKEN\" failed to update userAccountTable for index "
                + std::string(user_index.value()));
        }
    }

    return EC_Normal;
}

OFCondition AuthorisationManager::auth_by_secret(const std::string& host_id,
    const std::string& client_id,
    const std::string& authid,
    std::string_view secret,
    const std::function<void(somi::access::Credential&& credential)>& reader)
{
    if (authid.empty() || secret.empty())
        return EC_AuthMissingParameter;

    // проверяем разрешение на доступ от системы защиты
    if (!host_id.empty())
    {
        unsigned int block_timer = blocked(host_id, "userAccountTable");
        if (block_timer)
            return makeOFCondition(OFM_somiauth,
                EAuth_AuthorizationInvalid,
                OF_error,
                ("blocked for " + std::to_string(block_timer) + " seconds").c_str());
    }

    // идентификатор авторизованной сущности
    std::optional<std::string> signed_uid;
    std::string authname;
    std::optional<somi::props::ClientAccountTable::index_type> client_index;
    std::optional<somi::props::UserAccountTable::index_type> user_index;

    getPropertiesManager()->persistence().get_clientAccountTable().getById(authid,
        [this, &host_id, &signed_uid, &authname, &client_index, secret](const auto& index, const auto& entry)
        {
            client_index = index;
            if (!entry.enabled)
                return;
            if (entry.secret == secret)
            {
                signed_uid = entry.uid;
                authname = entry.id;
            }
            else
            {
                attacked(host_id, "userAccountTable");
            }
        });

    if (client_index.has_value() && !signed_uid.has_value())
    {
        somiVLOG_AUDIT(
            "Authenticate client by secret [%s] from [%s]: the provided credentials are invalid, expired or disabled",
            authid.c_str(),
            host_id.c_str());
        return EC_AuthorizationInvalid;
    }

    if (!signed_uid.has_value())
    {
        if (getPropertiesManager()->persistence().get_userAccountTable().getByName(authid,
                [this, &host_id, &signed_uid, &authname, &user_index, secret](const auto& index, const auto& entry)
                {
                    user_index = index;
                    if (!entry.enabled)
                        return;
                    if (entry.password == secret)
                    {
                        signed_uid = entry.uid;
                        authname = entry.name;
                        if (!entry.fullname.empty())
                            authname += '@' + entry.fullname;
                    }
                    else
                    {
                        attacked(host_id, "userAccountTable");
                    }
                })
            == EC_PropEntryNotFound)
        {
            attacked(host_id, "userAccountTable");
        }
    }

    // подтвердили подпись ?
    if (!signed_uid.has_value() || (!client_index.has_value() && !user_index.has_value()))
    {
        somiVLOG_AUDIT("Authenticate user by secret [%s] from [%s]: the provided credentials are invalid, expired or disabled",
            authid.c_str(),
            host_id.c_str());
        return EC_AuthorizationInvalid;
    }

    // итак, подпись подтверждена, идентификатор сущности известен
    // подготавливаем запись для таблицы токенов доступа
    somi::props::OauthAccessEntry tokens;
    somi::access::Scopes scopes_;

    tokens.issuer = "somi";

    tokens.client_id = client_id;
    tokens.authUid = signed_uid.value();
    if (client_index.has_value())
    {
        tokens.auth_id = std::to_string(client_index.value());
        tokens.auth_role = "client";
    }
    else
    {
        tokens.auth_id = std::to_string(user_index.value());
        tokens.auth_role = "user";
    }
    tokens.auth_name = authname;
    tokens.auth_addr = host_id;

    unsigned int access_token_expires_in = accessTokenExpiresIn(client_id);
    unsigned int refresh_token_expires_in = refreshTokenExpiresIn(client_id);
    tokens.access_token = make_token();
    tokens.issued = std::time(nullptr);
    tokens.expires = tokens.issued + access_token_expires_in;

    tokens.refresh_token = make_token();
    tokens.rt_issued = std::time(nullptr);
    tokens.rt_expires = tokens.issued + refresh_token_expires_in;

    // проходим по таблице определяющей наборы прав сущностей и запоминаем подходящие
    getPropertiesManager()->persistence().get_groupAccessTable().getEach(
        [&signed_uid, &scopes_]([[maybe_unused]] const auto& index, const auto& entry) -> bool
        {
            if (!entry.enabled)
                return true;

            if (std::any_of(entry.members.cbegin(),
                    entry.members.cend(),
                    [&signed_uid](const auto& m)
                    {
                        return m == signed_uid.value();
                    }))
            {
                // копируем из группы доступные области авторизации
                scopes_.assign(entry.roles);
            }
            return true;
        });
    tokens.scopes = scopes_.list();

    // создаём токен доступа
    OFCondition cond = m_table.add(
        [&tokens]([[maybe_unused]] const auto& index, auto& entry, auto& creator) -> OFCondition
        {
            entry = tokens;
            creator = "somi";
            return EC_Normal;
        });

    if (cond.bad())
    {
        std::string detail = "failed to issue tokens for " + authid;
        _somiVLOG_ERR("\"%s\" \"%s\" \"CREATE ACCESS TOKEN\" %s", host_id.c_str(), authid.c_str(), detail.c_str());
        return makeOFCondition(OFM_somiauth, EAuth_AuthorizationInvalid, OF_error, detail.c_str());
    }

    if (reader)
    {
        somi::access::Credential c{ true, client_id, signed_uid.value(), authid, tokens.auth_role, scopes_ };
        c.set_auth_name(tokens.auth_name);
        c.set_access_token(tokens.access_token, tokens.issued, access_token_expires_in);
        c.set_refresh_token(tokens.refresh_token, tokens.rt_issued, refresh_token_expires_in);
        reader(std::move(c));
    }

    somiVLOG_AUDIT(
        "AUTHENTICATED %s and CREATED access token [%s/%s/%s], refresh token [%s/%s/%s], auth id [%s], auth role [%s], auth address [%s], scopes {%s}, using secret phrase",
        tokens.auth_role.c_str(),
        tokens.access_token.c_str(),
        epoch2localtime_str(tokens.issued).c_str(),
        epoch2localtime_str(tokens.expires).c_str(),
        tokens.refresh_token.c_str(),
        epoch2localtime_str(tokens.rt_issued).c_str(),
        epoch2localtime_str(tokens.rt_expires).c_str(),
        tokens.auth_id.c_str(),
        tokens.auth_role.c_str(),
        tokens.auth_addr.c_str(),
        somi::access::to_string(tokens.scopes).c_str());

    // обновляем время последней успешной аутентификации
    if (client_index.has_value())
    {
        if (getPropertiesManager()
                ->persistence()
                .get_clientAccountTable()
                .update(client_index.value(),
                    []([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
                    {
                        auto acc_curLoginTime = std::time(nullptr);
                        entry.lastSignIn = acc_curLoginTime;
                        using EntryType = std::remove_cvref_t<decltype(entry)>;
                        change_mask.set(EntryType::FieldIndex::LastSignIn);
                        return true;
                    })
                .bad())
        {
            _somiLOG_ERR("\"" + host_id + "\" \"" + authid
                + "\" \"client\" \"CREATE ACCESS TOKEN\" failed to update clientAccountTable for index "
                + std::string(client_index.value()));
        }
    }
    else if (user_index.has_value())
    {
        if (getPropertiesManager()
                ->persistence()
                .get_userAccountTable()
                .update(user_index.value(),
                    []([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
                    {
                        auto acc_curLoginTime = std::time(nullptr);
                        entry.lastSignIn = acc_curLoginTime;
                        using EntryType = std::remove_cvref_t<decltype(entry)>;
                        change_mask.set(EntryType::FieldIndex::LastSignIn);
                        return true;
                    })
                .bad())
        {
            _somiLOG_ERR("\"" + host_id + "\" \"" + authid
                + "\" \"user\" \"CREATE ACCESS TOKEN\" failed to update userAccountTable for index "
                + std::string(user_index.value()));
        }
    }

    return EC_Normal;
}

OFCondition AuthorisationManager::auth_by_token(const std::string& host_id,
    const std::string& access_token,
    const std::function<void(somi::access::Credential&& credential)>& reader)
{
    bool authenticated = false;

    // проверяем разрешение на доступ от системы защиты
    if (!host_id.empty())
    {
        unsigned int block_timer = blocked(host_id, "userAccountTable");
        if (block_timer)
            return makeOFCondition(OFM_somiauth,
                EAuth_AuthorizationInvalid,
                OF_error,
                ("blocked for " + std::to_string(block_timer) + " seconds").c_str());
    }

    findAccessTokenEntry(access_token,
        [&authenticated, &reader]([[maybe_unused]] const auto& index, const auto& entry)
        {
            std::time_t now = std::time(nullptr);
            somi::access::Credential c{ false, entry.client_id, entry.authUid, entry.auth_id, entry.auth_role, entry.scopes };
            c.set_auth_name(entry.auth_name);
            c.set_access_token(entry.access_token, entry.issued, static_cast<unsigned int>(entry.expires - now));
            c.set_refresh_token(entry.refresh_token, entry.rt_issued, static_cast<unsigned int>(entry.rt_expires - now));
            if (entry.expires > now)
            {
                c.valid(true);
            }
            else
            {
                // время жизни токена доступа вышло
                c.valid(false, "The access token expired"sv);
            }
            authenticated = c.valid();
            if (reader)
            {
                reader(std::move(c));
            }
        });

    if (!authenticated)
    {
        attacked(host_id, "userAccountTable");
    }

    return authenticated ? EC_Normal : EC_AuthorizationInvalid;
}

OFCondition AuthorisationManager::auth_refresh_token(const std::string& host_id,
    const std::string& client_id,
    const std::string& refresh_token,
    const std::function<void(const std::string& access_token,
        unsigned int access_token_expires_in,
        const std::string& refresh_token,
        unsigned int refresh_token_expires_in,
        const somi::access::Scopes& scopes)>& reader)
{
    if (client_id.empty())
        return makeOFCondition(OFM_somiauth, EAuth_MissingParameter, OF_error, "A required parameter \"client_id\" is missing");

    if (refresh_token.empty())
        return makeOFCondition(
            OFM_somiauth, EAuth_MissingParameter, OF_error, "A required parameter \"refresh_token\" is missing");

    // проверяем разрешение на доступ от системы защиты
    if (!host_id.empty())
    {
        unsigned int block_timer = blocked(host_id, "userAccountTable");
        if (block_timer)
            return makeOFCondition(OFM_somiauth,
                EAuth_AuthorizationInvalid,
                OF_error,
                ("blocked for " + std::to_string(block_timer) + " seconds").c_str());
    }

    somi::props::OauthAccessTable::index_type rt_index;
    std::time_t now = std::time(nullptr);
    bool rt_valid = false;
    std::string rt_issuer;
    std::string prev_access_token;
    std::time_t prev_issued, prev_expires;
    std::string prev_refresh_token;
    std::time_t prev_rt_issued, prev_rt_expires;

    OFCondition cond = m_table.getByRefreshToken(refresh_token,
        [now,
            &client_id,
            &rt_index,
            &rt_valid,
            &rt_issuer,
            &prev_access_token,
            &prev_refresh_token,
            &prev_issued,
            &prev_expires,
            &prev_rt_issued,
            &prev_rt_expires](const auto& index, const auto& entry)
        {
            // требуем знания идентификатора клиента присвоенного токену
            if (client_id != entry.client_id)
                return;

            // для записи суперадминистратора вызов запрещён
            if (entry.auth_role == "supervisor"sv)
                return;

            rt_index = index;
            rt_issuer = entry.issuer;

            if (entry.rt_expires > now)
            {
                // копируем для аудита текущие данные токенов
                prev_access_token = entry.access_token;
                prev_refresh_token = entry.refresh_token;
                prev_issued = entry.issued;
                prev_rt_issued = entry.rt_issued;
                prev_expires = entry.expires;
                prev_rt_expires = entry.rt_expires;
                rt_valid = true;
            }
        });

    if (cond.bad())
    {
        _somiVLOG_DEBUG("Failed to get entry by refresh token %s: %s", refresh_token.c_str(), cond.text());
        return EC_AuthorizationInvalid;
    }

    if (!rt_valid)
    {
        _somiVLOG_DEBUG(
            "Failed to use refresh token %s: expired or wrong client_id %s", refresh_token.c_str(), client_id.c_str());
        return EC_AuthorizationInvalid;
    }

    // мы можем перегенерировать только токены выданные СОМИ
    if (rt_issuer != "somi")
        return EC_AuthorizationInappropriate;

    unsigned int access_token_expires_in = accessTokenExpiresIn(client_id);
    unsigned int refresh_token_expires_in = refreshTokenExpiresIn(client_id);

    somi::props::OauthAccessEntry tokens;

    cond = m_table.set(rt_index,
        [this, access_token_expires_in, refresh_token_expires_in, &tokens](
            [[maybe_unused]] const auto& index, auto& entry, auto& updater) -> OFCondition
        {
            // формируем новые токены
            entry.access_token = make_token();
            entry.issued = std::time(nullptr);
            entry.expires = entry.issued + access_token_expires_in;

            entry.refresh_token = make_token();
            entry.rt_issued = std::time(nullptr);
            entry.rt_expires = tokens.issued + refresh_token_expires_in;

            updater = "somi";

            tokens = entry;
            return EC_Normal;
        });

    if (cond.bad())
    {
        std::string detail = "failed to refresh tokens for index " + std::string(rt_index);

        _somiLOG_ERR("\"" + host_id + "\" \"" + client_id + "\" \"" + refresh_token + "\" \"REFRESH TOKEN\" " + detail);

        return EC_AuthInternalError;
    }

    if (reader)
    {
        reader(tokens.access_token, access_token_expires_in, tokens.refresh_token, refresh_token_expires_in, tokens.scopes);
    }

    somiVLOG_AUDIT(
        "RENEWED access token [%s/%s/%s], refresh token [%s/%s/%s] => access token [%s/%s/%s], refresh token [%s/%s/%s], auth id [%s], auth address [%s], scopes {%s}, by request",
        prev_access_token.c_str(),
        epoch2localtime_str(prev_issued).c_str(),
        epoch2localtime_str(prev_expires).c_str(),
        prev_refresh_token.c_str(),
        epoch2localtime_str(prev_rt_issued).c_str(),
        epoch2localtime_str(prev_rt_expires).c_str(),
        tokens.access_token.c_str(),
        epoch2localtime_str(tokens.issued).c_str(),
        epoch2localtime_str(tokens.expires).c_str(),
        tokens.refresh_token.c_str(),
        epoch2localtime_str(tokens.rt_issued).c_str(),
        epoch2localtime_str(tokens.rt_expires).c_str(),
        tokens.auth_id.c_str(),
        tokens.auth_addr.c_str(),
        somi::access::to_string(tokens.scopes).c_str());

    return EC_Normal;
}

OFCondition AuthorisationManager::auth_revoke_token(const std::string& token, [[maybe_unused]] std::string_view token_type_hint)
{
    if (token.empty())
        return makeOFCondition(OFM_somiauth, EAuth_MissingParameter, OF_error, "A required parameter \"token\" is missing");

    std::optional<somi::props::OauthAccessTable::index_type> token_index;

    m_table.getByAccessToken(token,
        [&token_index](const auto& index, [[maybe_unused]] const auto& entry)
        {
            token_index = index;
        });

    if (!token_index.has_value())
    {
        m_table.getByRefreshToken(token,
            [&token_index](const auto& index, [[maybe_unused]] const auto& entry)
            {
                token_index = index;
            });
    }

    if (token_index.has_value())
    {
        // удаляем запись
        OFCondition cond = m_table.remove(token_index.value(),
            []([[maybe_unused]] const auto& index, const auto& entry)
            {
                somiVLOG_AUDIT(
                    "REVOKED token [%s/%s/%s], refresh token [%s/%s/%s] scopes {%s}, auth id [%s], auth role [%s], auth address [%s]",
                    entry.access_token.c_str(),
                    epoch2localtime_str(entry.issued).c_str(),
                    epoch2localtime_str(entry.expires).c_str(),
                    entry.refresh_token.c_str(),
                    epoch2localtime_str(entry.rt_issued).c_str(),
                    epoch2localtime_str(entry.rt_expires).c_str(),
                    somi::access::to_string(entry.scopes).c_str(),
                    entry.auth_id.c_str(),
                    entry.auth_role.c_str(),
                    entry.auth_addr.c_str());
            });

        if (cond.bad() || cond == EC_PropEntryNotFound)
        {
            _somiVLOG_ERR("Token %s revocation failed: %s", token.c_str(), cond.text());
        }

        return cond;
    }

    return EC_PropEntryNotFound;
}

OFCondition AuthorisationManager::auth_get_supervisor_token(std::string& token)
{
    std::unique_lock locker(m_supervisor_tokens_mtx);

    if (m_supervisor_tokens_invalid || m_supervisor_tokens == nullptr || m_supervisor_tokens->is_invalid())
        return EC_AuthTokenNotFound;

    token = m_supervisor_tokens->access_token();
    return EC_Normal;
}

OFCondition AuthorisationManager::auth_introspect(const std::string& host_id,
    const std::string& client_id,
    const std::string& client_secret,
    const std::string& token,
    [[maybe_unused]] const std::string& token_type_hint,
    const std::function<void(somi::access::Credential&& credential)>& reader)
{
    if (client_id.empty() || client_secret.empty())
        return EC_AuthMissingParameter;

    // проверяем разрешение на доступ от системы защиты
    if (!host_id.empty())
    {
        unsigned int block_timer = blocked(host_id, "userAccountTable");
        if (block_timer)
            return makeOFCondition(OFM_somiauth,
                EAuth_AuthorizationInvalid,
                OF_error,
                ("blocked for " + std::to_string(block_timer) + " seconds").c_str());
    }

    // идентификатор авторизованной сущности
    std::optional<std::string> signed_uid;
    std::string authrole;
    std::string authname;
    std::optional<somi::props::ClientAccountTable::index_type> client_index;

    getPropertiesManager()->persistence().get_clientAccountTable().getById(client_id,
        [this, &host_id, &signed_uid, &authrole, &authname, &client_index, &client_secret](const auto& index, const auto& entry)
        {
            client_index = index;
            if (!entry.enabled)
                return;
            if (entry.secret == client_secret)
            {
                signed_uid = entry.uid;
                authrole = "client";
                authname = entry.id;
            }
            else
            {
                attacked(host_id, "userAccountTable");
            }
        });

    if (client_index.has_value() && !signed_uid.has_value())
    {
        somiVLOG_AUDIT(
            "Authenticate client by secret [%s] from [%s]: the provided credentials are invalid, expired or disabled",
            client_id.c_str(),
            host_id.c_str());
        return EC_AuthorizationInvalid;
    }

    bool found = false;

    m_table.getByAccessToken(token,
        [&found, &client_id, &reader]([[maybe_unused]] const auto& index, const auto& entry)
        {
            if (entry.auth_role == "client" && entry.client_id != client_id)
                // пока что разрешаем проверять сервисным аккаунтам и только свои токены
                return;

            std::time_t now = std::time(nullptr);
            somi::access::Credential c{ false, entry.client_id, entry.authUid, entry.auth_id, entry.auth_role, entry.scopes };
            c.set_auth_name(entry.auth_name);
            c.set_access_token(entry.access_token, entry.issued, static_cast<unsigned int>(entry.expires - now));
            c.set_refresh_token(entry.refresh_token, entry.rt_issued, static_cast<unsigned int>(entry.rt_expires - now));
            if (entry.expires > now)
            {
                c.valid(true);
            }
            else
            {
                // время жизни токена доступа вышло
                c.valid(false, "The access token expired"sv);
            }
            found = true;
            if (reader)
            {
                reader(std::move(c));
            }
        });

    if (!found)
    {
        m_table.getByRefreshToken(token,
            [&found, &client_id, &reader]([[maybe_unused]] const auto& index, const auto& entry)
            {
                if (entry.client_id != client_id)
                    // пока что разрешаем проверять истинность токена только его владельцу
                    return;

                std::time_t now = std::time(nullptr);
                somi::access::Credential c{
                    false, entry.client_id, entry.authUid, entry.auth_id, entry.auth_role, entry.scopes
                };
                c.set_auth_name(entry.auth_name);
                c.set_access_token(entry.access_token, entry.issued, static_cast<unsigned int>(entry.expires - now));
                c.set_refresh_token(entry.refresh_token, entry.rt_issued, static_cast<unsigned int>(entry.rt_expires - now));
                if (entry.rt_expires > now)
                {
                    c.valid(true);
                }
                else
                {
                    // время жизни токена доступа вышло
                    c.valid(false, "The refresh token expired"sv);
                }
                found = true;
                if (reader)
                {
                    reader(std::move(c));
                }
            });
    }

    if (!found)
        return EC_PropEntryNotFound;

    return EC_Normal;
}

}
}