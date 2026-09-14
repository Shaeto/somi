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

#include <somi/data/keyvalues.h>

#include "keyvalues_pgsql.h"
#include "keyvalues_sqlite.h"

#include <memory>

// PGcache related
static bool g_bUsePGcache = false;
static bool g_bCacheInit = false;

static std::unique_ptr<KeyValuesSQLite> g_memoryCacheSQLite;
static std::unique_ptr<KeyValuesPG> g_memoryCachePG;

namespace somi
{

namespace data
{

OFCondition InitKeyValues(bool use_pgsql, const std::string& conn_str)
{
    if (g_bCacheInit)
        return EC_Normal;

    OFCondition cond = EC_Normal;

    if (use_pgsql)
    {
        g_bUsePGcache = true;
        g_memoryCachePG = std::make_unique<KeyValuesPG>(conn_str);
        cond = g_memoryCachePG->open();
    }
    else
    {
        g_bUsePGcache = false;
        g_memoryCacheSQLite = std::make_unique<KeyValuesSQLite>(conn_str);
        cond = g_memoryCacheSQLite->open();
    }
    g_bCacheInit = true;

    return cond;
}

KeyValues* getKeyValues()
{
    if (g_bUsePGcache)
        return g_memoryCachePG.get();

    return g_memoryCacheSQLite.get();
}

void FreeKeyValues()
{
    g_memoryCacheSQLite.reset();
    g_memoryCachePG.reset();
}

}
}