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
    _somiVLOG_INFO("VNA default retention period = %d", get_vnaDefaultRetentionPeriod());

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

int SomiVNA::get_vnaDefaultRetentionPeriod(void) const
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
