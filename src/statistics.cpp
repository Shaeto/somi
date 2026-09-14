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
