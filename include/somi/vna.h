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

    int get_vnaDefaultRetentionPeriod(void) const;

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
