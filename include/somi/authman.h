#ifndef NSSOMI_AUTHORISATION_MANAGER_H
#define NSSOMI_AUTHORISATION_MANAGER_H

#include <somi/auth/provider.h>
#include <somi/parallel/worker.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/entity.h>
#include <somi/properties/oauthaccesstable.h>
#include <atomic>
#include <functional>
#include <string>
#include <string_view>

namespace somi
{

namespace net
{
class BrutForceProtection;
}

namespace access
{

class SupervisorTokens;

/** класс реализующий логику слежения и управления состоянием
 *  таблиц токенов доступа, групповых разрешений и аккаунтов
 */
class AuthorisationManager : public somi::TableManager<somi::props::TableEntity<somi::props::OauthAccessTable>>,
                             public somi::auth::provider,
                             public somi::parallel::worker,
                             public somi::parallel::waiting,
                             public SomiLogger
{
public:
    AuthorisationManager(somi::props::TableEntity<somi::props::OauthAccessTable>& table);
    ~AuthorisationManager() override;

    bool findAccessTokenEntry(const std::string& access_token,
        const std::function<void(const somi::props::OauthAccessTable::index_type& index,
            const somi::props::OauthAccessTable::entry_type& entry)>& reader) const;

    unsigned int accessTokenExpiresIn(std::string_view client_id) const;

    unsigned int refreshTokenExpiresIn(std::string_view client_id) const;

    unsigned int getAccessTokenCount() const;

    unsigned int getAccessTokenMaxNumberPerClientAddress() const;

    bool get_auth_scope(std::string_view urn,
        const std::function<void(std::string_view urn, const somi::access::Scope& scope)>& reader) override;

    bool get_auth_secret_params(
        const std::string& authid, std::string& secret_salt, unsigned int& secret_keylen, unsigned int& iterations) override;

    OFCondition auth_by_signature(const std::string& host_id,
        const std::string& client_id,
        const std::string& authid,
        std::string_view message,
        std::string_view signature,
        const std::function<void(somi::access::Credential&& credential)>& reader) override;

    OFCondition auth_by_secret(const std::string& host_id,
        const std::string& client_id,
        const std::string& authid,
        std::string_view secret,
        const std::function<void(somi::access::Credential&& credential)>& reader) override;

    OFCondition auth_by_token(const std::string& host_id,
        const std::string& access_token,
        const std::function<void(somi::access::Credential&& credential)>& reader) override;

    OFCondition auth_refresh_token(const std::string& host_id,
        const std::string& client_id,
        const std::string& refresh_token,
        const std::function<void(const std::string& access_token,
            unsigned int access_token_expires_in,
            const std::string& refresh_token,
            unsigned int refresh_token_expires_in,
            const somi::access::Scopes& scopes)>& reader) override;

    OFCondition auth_revoke_token(const std::string& token, std::string_view token_type_hint) override;

    OFCondition auth_get_supervisor_token(std::string& token) override;

    OFCondition auth_introspect(const std::string& host_id,
        const std::string& client_id,
        const std::string& client_secret,
        const std::string& token,
        const std::string& token_type_hint,
        const std::function<void(somi::access::Credential&& credential)>& reader) override;

    // проверка наличия временной блокировки к ресурсу
    unsigned int blocked(std::string_view host_id, std::string_view resource);

    // уведомляем о попытке атаки
    unsigned int attacked(std::string_view host_id, std::string_view resource);

    // создаёт текстовое представление access или refresh токена
    // @param len целое число - длина начальных данных в байтах
    std::string make_token(unsigned int len = 64);

private:
    // администратор фиксации факта атаки на ресурс и выдачи штрафов
    std::unique_ptr<somi::net::BrutForceProtection> m_brute_force_protection;
    // токены доступа системного супер-администратора СОМИ
    std::unique_ptr<SupervisorTokens> m_supervisor_tokens;
    // флаг указывающий на недействительность токена супер-администратора
    std::atomic<bool> m_supervisor_tokens_invalid;
    // разделение доступа к m_supervisor_tokens
    std::mutex m_supervisor_tokens_mtx;

    void run() override final;

    // проверяет состояние токенов супервайзера, пересоздаёт при необходимости
    void check_supervisor_tokens();

    // уведомляем о факте появления недоверия к токенам суперадминистратора
    // @param index опциональный индекс записи
    void invalidate_supervisor_tokens(const somi::props::OauthAccessTable::index_type& index);
};

}
}
#endif  // NSSOMI_AUTHORISATION_MANAGER_H