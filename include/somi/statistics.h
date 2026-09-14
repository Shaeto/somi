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

#ifndef NSSOMI_STATISTICS_H
#define NSSOMI_STATISTICS_H

#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif

#include <stdint.h>
#include <mutex>

class SomiNetworkStatistics
{
public:
    SomiNetworkStatistics()
    {
        m_networkBytesReceived = 0;
        m_networkBytesSent = 0;
        m_networkBytesSentOriginated = 0;
        m_networkReceiveTime = 0;
        m_networkTransmitTime = 0;
    }

    uint64_t getNetworkTransmitTime() const
    {
        return m_networkTransmitTime;
    }

    uint64_t getNetworkReceiveTime() const
    {
        return m_networkReceiveTime;
    }

    uint64_t getNetworkBytesReceived() const
    {
        return m_networkBytesReceived;
    }

    uint64_t getNetworkBytesSent() const
    {
        return m_networkBytesSent;
    }

    uint64_t getNetworkBytesSentOriginated() const
    {
        return m_networkBytesSentOriginated;
    }

    virtual void updateNetworkStatistics(
        int64_t received, int64_t receive_time, int64_t sent, int64_t sent_orig, int64_t transmit_time);

protected:
private:
    std::mutex m_networkStatisticsMutex;

    uint64_t m_networkBytesReceived;
    uint64_t m_networkBytesSent;
    uint64_t m_networkBytesSentOriginated;
    uint64_t m_networkReceiveTime;
    uint64_t m_networkTransmitTime;
};

class SomiNetworkTableStatistics
{
public:
    virtual void updateTableNetworkStatistics(unsigned int entry_index,
        int64_t received,
        int64_t receive_time,
        int64_t sent,
        int64_t sent_orig,
        int64_t transmit_time)
        = 0;
};

class SomiNetworkStatisticsStopWatch
{
public:
    SomiNetworkStatisticsStopWatch();

    SomiNetworkStatisticsStopWatch(SomiNetworkStatistics* client) : SomiNetworkStatisticsStopWatch()
    {
        m_client = client;
    }

    SomiNetworkStatisticsStopWatch(unsigned int index, SomiNetworkTableStatistics* table_client)
    : SomiNetworkStatisticsStopWatch()
    {
        m_table_index = index;
        m_table_client = table_client;
    }

    SomiNetworkStatisticsStopWatch(SomiNetworkStatistics* client, unsigned int index, SomiNetworkTableStatistics* table_client)
    : SomiNetworkStatisticsStopWatch()
    {
        m_client = client;
        m_table_index = index;
        m_table_client = table_client;
    }

    ~SomiNetworkStatisticsStopWatch();

    void start();

    void start(SomiNetworkStatistics* client)
    {
        m_client = client;
        start();
    }

    void start(unsigned int index, SomiNetworkTableStatistics* table_client)
    {
        m_table_index = index;
        m_table_client = table_client;
        start();
    }

    void update(int64_t received, int64_t sent, int64_t sent_orig);

    void stop();

    uint64_t getNetworkTransmitTime() const
    {
        return m_networkTransmitTime;
    }

    uint64_t getNetworkReceiveTime() const
    {
        return m_networkReceiveTime;
    }

    uint64_t getNetworkBytesReceived() const
    {
        return m_networkBytesReceived;
    }

    uint64_t getNetworkBytesSent() const
    {
        return m_networkBytesSent;
    }

    uint64_t getNetworkBytesSentOriginated() const
    {
        return m_networkBytesSentOriginated;
    }

protected:
private:
    bool m_started;

    uint64_t m_networkBytesReceived;
    uint64_t m_networkBytesSent;
    uint64_t m_networkBytesSentOriginated;
    uint64_t m_networkReceiveTime;
    uint64_t m_networkTransmitTime;

    uint64_t m_networkActivityStartTime, m_networkActivityLastFinishTime;

    SomiNetworkStatistics* m_client;
    unsigned int m_table_index;
    SomiNetworkTableStatistics* m_table_client;
};

#endif
