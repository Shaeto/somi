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
#include <regex>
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
    const Json::Value c = json["password"];
    if (mode == EntryReadMode::kAdd || c.type() != Json::nullValue)
    {
        if (!c.isString())
            return makeOFCondition(
                OFM_somiprops, EPropCond_InvalidValue, OF_error, "property password has invalid type");

        std::string userAccountPassword = c.asString();

        if (userAccountPassword.length())
        {
            switch (getPropertiesManager()->persistence().get_passwordPolicyPattern().get().passwordPolicyPattern)
            {
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kAny:
                    // дозволен любой пароль
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1l_1n:
                    // минимум 8 символов из них минимум 1 буква 1 цифра
                    {
                        const std::regex complexity_regex(R"(^(?=.*[A-Za-z])(?=.*\d)[A-Za-z\d]{8,}$)", std::regex::ECMAScript);

                        if (!std::regex_match(userAccountPassword, complexity_regex))
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one letter and one number");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1l_1n_1s:
                    // минимум 8 символов из них минимум 1 буква 1 цифра 1 спец символ
                    {
                        const std::regex complexity_regex(
                            R"(^(?=.*[A-Za-z])(?=.*\d)(?=.*[@$!%*#?&])[A-Za-z\d@$!%*#?&]{8,}$)", std::regex::ECMAScript);

                        if (!std::regex_match(userAccountPassword, complexity_regex))
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one letter, one number and one special character");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1ul_1ll_1n:
                    // минимум 8 символов из них минимум 1 буква заглавная 1 буква прописная 1 цифра
                    {
                        const std::regex complexity_regex(
                            R"(^(?=.*[a-z])(?=.*[A-Z])(?=.*\d)(?=.*[@$!%*?&])[A-Za-z\d@$!%*?&]{8,}$)", std::regex::ECMAScript);

                        if (!std::regex_match(userAccountPassword, complexity_regex))
                            return makeOFCondition(OFM_somiprops,
                                EPropCond_InvalidValue,
                                OF_error,
                                "Password must contain minimum eight characters, at least one uppercase letter, one lowercase letter and one number");
                    }
                    break;
                case PasswordPolicyPatternProp::PasswordPolicyPattern::kMin8_1ul_1ll_1n_1s:
                    // минимум 8 символов из них минимум 1 буква заглавная 1 буква прописная 1 цифра 1 спец символ
                    {
                        const std::regex complexity_regex(
                            R"(^(?=.*[a-z])(?=.*[A-Z])(?=.*\d)(?=.*[@$!%*?&])[A-Za-z\d@$!%*?&]{8,10}$)",
                            std::regex::ECMAScript);

                        if (!std::regex_match(userAccountPassword, complexity_regex))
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