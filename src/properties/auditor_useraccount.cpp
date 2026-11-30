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

#include <somi/properties/auditors/useraccount.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/crypto/pbkdf2hmacstr.h>
#include <somi/error.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/entry.h>
#include <somi/properties/error.h>
#include <somi/properties/scalars.h>
#include <somi/properties/useraccountentry.h>
#include <ctime>
#include <string>

#include "json/value.h"

namespace somi
{

namespace props
{

namespace Auditors
{

OFCondition UserAccount::audit(
    const Json::Value& json, const UserAccountEntry& origEntry, UserAccountEntry& newEntry, EntryReadMode mode)
{
    // в режиме чтения из хранилища никаких проверок и изменений с записью не производим
    if (mode == EntryReadMode::kStorage)
        return EC_Normal;

    // проверяем качество нового пароля, если он предоставлен либо если это новая запись
    const Json::Value psw = json["password"];
    if (mode == EntryReadMode::kAdd || psw.type() != Json::nullValue)
    {
        if (!psw.isString())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property password has invalid type");

        std::string userAccountPassword = psw.asString();

        if (userAccountPassword.length())
        {
            switch (getPropertiesManager()->persistence().get_passwordPolicyPattern().get().passwordPolicyPattern)
            {
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kAny:
                    // дозволен любой пароль длиной не менее 4 символов
                    {
                        bool ok_len = userAccountPassword.length() >= 4;
                        if (!ok_len)
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum four characters");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1l_1n:
                    // минимум 8 символов из них минимум 1 буква 1 цифра
                    {
                        bool ok_len = userAccountPassword.length() >= 8;
                        bool has_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isalpha(c);
                            });
                        bool has_digit = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isdigit(c);
                            });

                        if (!ok_len || !has_letter || !has_digit)
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one letter and one number");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1l_1n_1s:
                    // минимум 8 символов из них минимум 1 буква 1 цифра 1 спец символ
                    {
                        bool ok_len = userAccountPassword.length() >= 8;
                        bool has_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isalpha(c);
                            });
                        bool has_digit = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isdigit(c);
                            });
                        constexpr std::string_view special_chars = "!@#$%^&*()-_=+[]{}|;:',.<>/?`~";
                        bool has_special = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [special_chars](char c)
                            {
                                return special_chars.find(c) != std::string_view::npos;
                            });
                        if (!ok_len || !has_letter || !has_digit || !has_special)
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one letter, one number and one special character");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1ul_1ll_1n:
                    // минимум 8 символов из них минимум 1 буква заглавная 1 буква прописная 1 цифра
                    {
                        bool ok_len = userAccountPassword.length() >= 8;
                        bool has_upper_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isupper(c);
                            });
                        bool has_lower_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::islower(c);
                            });
                        bool has_digit = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isdigit(c);
                            });
                        if (!ok_len || !has_upper_letter || !has_lower_letter || !has_digit)
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one uppercase letter, one lowercase letter and one number");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1ul_1ll_1n_1s:
                    // минимум 8 символов из них минимум 1 буква заглавная 1 буква прописная 1 цифра 1 спец символ
                    {
                        bool ok_len = userAccountPassword.length() >= 8;
                        bool has_upper_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isupper(c);
                            });
                        bool has_lower_letter = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::islower(c);
                            });
                        bool has_digit = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [](unsigned char c)
                            {
                                return std::isdigit(c);
                            });
                        constexpr std::string_view special_chars = "!@#$%^&*()-_=+[]{}|;:',.<>/?`~";
                        bool has_special = std::any_of(userAccountPassword.begin(),
                            userAccountPassword.end(),
                            [special_chars](char c)
                            {
                                return special_chars.find(c) != std::string_view::npos;
                            });
                        if (!ok_len || !has_upper_letter || !has_lower_letter || !has_digit || !has_special)
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one uppercase letter, one lowercase letter, one number and one special character");
                    }
                    break;
            }

            // если уже был пароль до этого то сбрасываем флаг необходимости срочной замены пароля
            if (!origEntry.password.empty())
            {
                newEntry.lastPasswordChange = std::time(nullptr);
                newEntry.requireChangePassword = false;
            }
        }
    }
    return EC_Normal;
}
}

}
}