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

#include <somi/properties/auditors/clientaccount.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/crypto/pbkdf2hmacstr.h>
#include <somi/error.h>
#include <somi/properties/clientaccountentry.h>
#include <somi/properties/entry.h>
#include <somi/properties/error.h>
#include <ctime>
#include <string>

#include "json/value.h"

namespace somi
{

namespace props
{

namespace Auditors
{

OFCondition ClientAccount::audit(
    const Json::Value& json, const ClientAccountEntry& origEntry, ClientAccountEntry& newEntry, EntryReadMode mode)
{
    // в режиме чтения из хранилища никаких проверок и изменений с записью не производим
    if (mode == EntryReadMode::kStorage)
        return EC_Normal;

    const Json::Value id = json["id"];
    if (id.asString().find("somi-") == 0)
    {
        return makeOFCondition(
            OFM_somiprops, EPropCond_InvalidValue, OF_error, "Prefix \"somi-\" is reserved please change it");
    }

    // проверяем качество нового пароля, если он предоставлен
    const Json::Value c = json["secret"];
    if (c.type() != Json::nullValue)
    {
        if (!c.isString())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property clientSecret has invalid type");

        std::string clientSecret = c.asString();

        if (clientSecret.length())
        {
            if (clientSecret.length() < 32)
            {
                return makeOFCondition(
                    OFM_somiprops, EPropCond_InvalidValue, OF_error, "Client secret must contain minimum 32 characters");
            }

            // если уже был секрет до этого то сбрасываем флаг необходимости срочной замены секрета
            if (!origEntry.secret.empty())
            {
                newEntry.lastSecretChange = std::time(nullptr);
            }
        }
    }
    return EC_Normal;
}
}

}
}