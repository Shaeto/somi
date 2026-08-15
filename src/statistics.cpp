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

#include <somi/statistics.h>
#include <somi/utils/utils.h>

void SomiNetworkStatistics::updateNetworkStatistics(
    int64_t received, int64_t receive_time, int64_t sent, int64_t sent_orig, int64_t transmit_time)
{
    std::unique_lock locker(m_networkStatisticsMutex);

    m_networkBytesReceived += received;
    m_networkReceiveTime += receive_time;
    m_networkBytesSent += sent;
    m_networkBytesSentOriginated += sent_orig;
    m_networkTransmitTime += transmit_time;
}

SomiNetworkStatisticsStopWatch::SomiNetworkStatisticsStopWatch()
{
    m_started = false;

    m_client = nullptr;
    m_table_index = 0;
    m_table_client = nullptr;

    m_networkBytesReceived = 0;
    m_networkBytesSent = 0;
    m_networkBytesSentOriginated = 0;
    m_networkReceiveTime = 0;
    m_networkTransmitTime = 0;

    m_networkActivityStartTime = 0;
    m_networkActivityLastFinishTime = 0;
}

SomiNetworkStatisticsStopWatch::~SomiNetworkStatisticsStopWatch()
{
    stop();
}

void SomiNetworkStatisticsStopWatch::start()
{
    if (!m_started)
    {
        m_networkActivityStartTime = getUpTimeMilliseconds();
    }
}

void SomiNetworkStatisticsStopWatch::update(int64_t received, int64_t sent, int64_t sent_orig)
{
    if (!m_started)
        start();

    m_networkBytesReceived += received;
    m_networkBytesSent += sent;
    m_networkBytesSentOriginated += sent_orig;

    m_networkActivityLastFinishTime = getUpTimeMilliseconds();

    uint64_t networkReceiveTime_ = m_networkActivityLastFinishTime - m_networkActivityStartTime;
    uint64_t networkTransmitTime_ = networkReceiveTime_;

    uint64_t delta_networkReceiveTime = networkReceiveTime_ - m_networkReceiveTime;
    uint64_t delta_networkTransmitTime = networkTransmitTime_ - m_networkTransmitTime;

    if (received || sent || sent_orig || delta_networkReceiveTime || delta_networkTransmitTime)
    {
        if (m_client)
            m_client->updateNetworkStatistics(received, delta_networkReceiveTime, sent, sent_orig, delta_networkTransmitTime);
        if (m_table_client)
            m_table_client->updateTableNetworkStatistics(
                m_table_index, received, delta_networkReceiveTime, sent, sent_orig, delta_networkTransmitTime);
    }

    m_networkReceiveTime = networkReceiveTime_;
    m_networkTransmitTime = networkTransmitTime_;
}

void SomiNetworkStatisticsStopWatch::stop()
{
    if (m_started)
    {
        update(0, 0, 0);
        m_started = false;
    }
    m_client = nullptr;
    m_table_client = nullptr;
}
