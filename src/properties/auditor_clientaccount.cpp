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