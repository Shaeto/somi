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

#include <somi/vnastudycomps.h>
#include <somi/vnastudyrets.h>
#include <somi/vna.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/scalars.h>
#include <memory>
#include <string>

SomiVNA::SomiVNA() : SomiLogger(getLogStorageFactory(), SOMI_DICOMVNA_LOG)
{
    m_opened = false;
}

SomiVNA::~SomiVNA()
{
    close();
}

bool SomiVNA::open(void)
{
    if (m_opened)
        return false;

    m_compressionSettings = std::make_unique<SomiVnaStudyCompressionManager>();
    m_compressionSettings->open();
    _somiLOG_INFO("VNA Compression Settings Manager started");

    m_retentionSettings = std::make_unique<SomiVnaStudyRetentionManager>();
    m_retentionSettings->open();
    _somiLOG_INFO("VNA Retention Settings Manager started");

    _somiVLOG_INFO("VNA is %s", isEnabled() ? "enabled" : "disabled");
    _somiVLOG_INFO("VNA default compression method = %s", get_vnaDefaultCompressionMethod().c_str());
    _somiVLOG_INFO("VNA default retention period = %u", get_vnaDefaultRetentionPeriod());

    m_opened = true;

    return true;
}

void SomiVNA::close()
{
    if (!m_opened)
        return;

    if (m_retentionSettings)
    {
        _somiLOG_INFO("Stopping VNA Retention Settings Manager...");
        m_retentionSettings.reset();
    }
    if (m_compressionSettings)
    {
        _somiLOG_INFO("Stopping VNA Compression Settings Manager...");
        m_compressionSettings.reset();
    }

    m_opened = false;
}


bool SomiVNA::get_vnaEnabled(void) const
{
    return getPropertiesManager()->persistence().get_vnaEnabled().get().vnaEnabled;
}

std::string SomiVNA::get_vnaDefaultCompressionMethod(void) const
{
    return getPropertiesManager()->persistence().get_vnaDefaultCompressionMethod().get().vnaDefaultCompressionMethod;
}

unsigned int SomiVNA::get_vnaDefaultRetentionPeriod(void) const
{
    return getPropertiesManager()->persistence().get_vnaDefaultRetentionPeriod().get().vnaDefaultRetentionPeriod;
}

#if 0
bool SomiVNA::hasRetention(const std::string& storageName)
{
    if (!m_retentionSettings)
        return false;

    return m_retentionSettings->hasRetention(storageName);
}

bool SomiVNA::getRetention(const std::string& storageName, deQList& rules)
{
    if (!m_retentionSettings)
        return false;

    return m_retentionSettings->getRetention(storageName, rules);
}
#endif
