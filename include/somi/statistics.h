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
