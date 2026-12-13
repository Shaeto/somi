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

#ifndef NSSOMI_VNA_H
#define NSSOMI_VNA_H

#include <somi/config.h>
#include <somi/logfactory.h>
#include <somi/enums.h>

class SomiVnaStudyCompressionManager;
class SomiVnaStudyRetentionManager;

class SomiVNA : public SomiLogger
{
public:
    SomiVNA();
    ~SomiVNA() override;

    SomiVnaStudyCompressionManager* compressionSettings()
    {
        return m_compressionSettings.get();
    }

    SomiVnaStudyRetentionManager* retentionSettings()
    {
        return m_retentionSettings.get();
    }

    unsigned int get_vnaDefaultRetentionPeriod(void) const;

    std::string get_vnaDefaultCompressionMethod(void) const;

    bool get_vnaEnabled(void) const;

    bool commitDefaults();

    void close();
    bool open();

    bool isEnabled() const
    {
        return get_vnaEnabled() == _true;
    }

    // bool hasRetention(const std::string& storageName);
    // bool getRetention(const std::string& storageName, deQList& rules);

protected:
    std::unique_ptr<SomiVnaStudyCompressionManager> m_compressionSettings;
    std::unique_ptr<SomiVnaStudyRetentionManager> m_retentionSettings;

private:
    bool m_opened;
};

#endif
