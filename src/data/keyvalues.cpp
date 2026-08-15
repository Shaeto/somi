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