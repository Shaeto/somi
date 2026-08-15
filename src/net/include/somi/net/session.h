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

#ifndef NSSOMI_SESSION_H
#define NSSOMI_SESSION_H

#include <somi/net/address.h>
#include <stdint.h>
#include <string>
#include <string_view>

namespace somi
{

namespace net
{

class Session
{
public:
    Session() : m_msgId(0), m_cid(0), m_start_time(0), m_end_time(0)
    {
    }

    Session(uint64_t cid, const somi::net::Address& callingAddress, const somi::net::Address& calledAddress);

    Session(const Session& that) noexcept = default;

    Session(Session&& that) noexcept = default;

    Session& operator=(const Session& that) noexcept = default;

    virtual ~Session()
    {
    }

    const somi::net::Address& callingAddress() const
    {
        return m_callingAddress;
    }

    void callingAddress(const somi::net::Address& a)
    {
        m_callingAddress = a;
    }

    void callingScheme(somi::net::Scheme::Type scheme)
    {
        m_callingAddress.scheme(scheme);
    }

    void callingHost(std::string_view value)
    {
        m_callingAddress.host(value);
    }

    std::string callingHost() const
    {
        return m_callingAddress.host().toString();
    }

    int callingPort() const
    {
        return m_callingAddress.port().tcp_port();
    }

    const somi::net::Address& calledAddress() const
    {
        return m_calledAddress;
    }

    void calledAddress(const somi::net::Address& a)
    {
        m_calledAddress = a;
    }

    void calledScheme(somi::net::Scheme::Type scheme)
    {
        m_calledAddress.scheme(scheme);
    }

    void calledHost(std::string_view value)
    {
        m_calledAddress.host(value);
    }

    std::string calledHost() const
    {
        return m_calledAddress.host().toString();
    }

    int calledPort() const
    {
        return m_calledAddress.port().tcp_port();
    }

    void calledPort(int value)
    {
        m_calledAddress.port(value);
    }

    const somi::net::Address& destAddress() const
    {
        return m_destAddress;
    }

    void destAddress(const somi::net::Address& a)
    {
        m_destAddress = a;
    }

    void destScheme(somi::net::Scheme::Type scheme)
    {
        m_destAddress.scheme(scheme);
    }

    void destHost(std::string_view value)
    {
        m_destAddress.host(value);
    }

    std::string destHost() const
    {
        return m_destAddress.host().toString();
    }

    int destPort() const
    {
        return m_destAddress.port().tcp_port();
    }

    void destPort(int value)
    {
        m_destAddress.port(value);
    }

    unsigned int msgId() const
    {
        return m_msgId;
    }

    void msgId(unsigned int value)
    {
        m_msgId = value;
    }

    uint64_t cid() const
    {
        return m_cid;
    }

    void cid(uint64_t cid)
    {
        m_cid = cid;
    }

    uint64_t startTime() const
    {
        return m_start_time;
    }
    void startTime(uint64_t start_time)
    {
        m_start_time = start_time;
    }

    uint64_t endTime() const
    {
        return m_end_time;
    }

    void endTime(uint64_t end_time)
    {
        m_end_time = end_time;
    }

protected:
    somi::net::Address m_callingAddress;
    somi::net::Address m_calledAddress;
    somi::net::Address m_destAddress;

    unsigned int m_msgId;
    uint64_t m_cid;

    // session start&end time (epoch in ms)
    uint64_t m_start_time, m_end_time;
};

class DicomSession : public Session
{
public:
    using Session::Session;

    DicomSession(const DicomSession& that) noexcept = default;

    DicomSession(DicomSession&& that) noexcept = default;

    DicomSession& operator=(const DicomSession& that) noexcept = default;

    void callingAE(std::string value)
    {
        m_callingAddress.aetitle(value);
    }

    std::string callingAE() const
    {
        return m_callingAddress.aetitle();
    }

    void calledAE(std::string value)
    {
        m_calledAddress.aetitle(value);
    }

    std::string calledAE() const
    {
        return m_calledAddress.aetitle();
    }

    void destAE(std::string value)
    {
        m_destAddress.aetitle(value);
    }

    std::string destAE() const
    {
        return m_destAddress.aetitle();
    }
};

class HL7Session : public Session
{
public:
    using Session::Session;

    HL7Session(const HL7Session& that) noexcept = default;

    HL7Session(HL7Session&& that) noexcept = default;

    HL7Session& operator=(const HL7Session& that) noexcept = default;
};

}
}
#endif
