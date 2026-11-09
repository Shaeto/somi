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

#ifndef NSSOMI_NETWORK_STATISTIC_H
#define NSSOMI_NETWORK_STATISTIC_H

#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif

#include <stdint.h>
#include <mutex>

namespace somi
{

namespace net
{

class Statistic
{
public:
    Statistic() noexcept
    {
        m_networkBytesReceived = 0;
        m_networkBytesSent = 0;
        m_networkBytesSentOriginated = 0;
        m_networkReceiveTime = 0;
        m_networkTransmitTime = 0;
    }

    virtual ~Statistic()
    {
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

    virtual void updateNetworkStatistic(
        uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time);

protected:
private:
    std::mutex m_networkStatisticMutex;

    uint64_t m_networkBytesReceived;
    uint64_t m_networkBytesSent;
    uint64_t m_networkBytesSentOriginated;
    uint64_t m_networkReceiveTime;
    uint64_t m_networkTransmitTime;
};

class TableStatistic
{
public:
    virtual void updateTableNetworkStatistic(unsigned int entry_index,
        uint64_t received,
        uint64_t receive_time,
        uint64_t sent,
        uint64_t sent_orig,
        uint64_t transmit_time)
        = 0;

    virtual ~TableStatistic()
    {
    }
};

class StatisticStopWatch
{
public:
    StatisticStopWatch();

    StatisticStopWatch(Statistic* client) : StatisticStopWatch()
    {
        m_client = client;
    }

    StatisticStopWatch(unsigned int index, TableStatistic* table_client) : StatisticStopWatch()
    {
        m_table_index = index;
        m_table_client = table_client;
    }

    StatisticStopWatch(Statistic* client, unsigned int index, TableStatistic* table_client) : StatisticStopWatch()
    {
        m_client = client;
        m_table_index = index;
        m_table_client = table_client;
    }

    ~StatisticStopWatch();

    void start();

    void start(Statistic* client)
    {
        m_client = client;
        start();
    }

    void start(unsigned int index, TableStatistic* table_client)
    {
        m_table_index = index;
        m_table_client = table_client;
        start();
    }

    void update(uint64_t received, uint64_t sent, uint64_t sent_orig);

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

    Statistic* m_client;
    unsigned int m_table_index;
    TableStatistic* m_table_client;
};

}  // namespace net
}  // namespace somi

#endif
