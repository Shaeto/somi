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

#ifndef NSSOMI_IPCEVENT_H
#define NSSOMI_IPCEVENT_H

#include <string>
#include <list>
#include <map>
#include <vector>

class SomiTCPSocket;

class SomiIPCEvent
{
public:
    SomiIPCEvent(const std::string& event_name,
        const std::string& event_uid,
        const std::string& inreplyto_uid,
        const std::string& event_body,
        const std::string& sender,
        const std::string& recipient,
        unsigned int event_timeout = 0,
        std::string event_flags = "");

    SomiIPCEvent(const SomiIPCEvent& event);

    SomiIPCEvent();

    ~SomiIPCEvent();

    SomiIPCEvent& operator=(const SomiIPCEvent& that);

    void clear();

    const std::string& getSender() const;
    void setSender(const std::string& sender);

    const std::string& getRecipient() const;
    void setRecipient(const std::string& value);

    const std::string& getName() const;
    void setName(const std::string& value);

    const std::string& getUid() const;
    void setUid(const std::string& value);

    const std::string& getInReplyToUid() const;
    void setInReplyToUid(const std::string& value);

    const std::string& getBody() const;
    void setBody(const std::string& value);

    unsigned int getTimeout() const;
    void setTimeout(unsigned int value);

    const std::string& getFlags() const;
    void setFlags(const std::string& value);

    static bool readPacket(SomiTCPSocket& s, unsigned char*& buf, size_t& size, unsigned int ms_timeout);
    bool parsePacket(unsigned char* packet, size_t size);
    bool read(SomiTCPSocket& s, unsigned int ms_timeout);

    bool unparsePacket(std::vector<unsigned char>& packet) const;
    bool write(SomiTCPSocket& s, unsigned int ms_timeout) const;

    std::string getInfo() const;

    bool store(std::string path);

    bool read(std::string path);

    bool remove() const;

    bool addFile(std::string path, std::string name, bool embed = false, bool move = false, bool removeAfter = false);
    bool getFilePath(std::string name, std::string& path) const;

    void addOther(const std::string& name, const std::string& value);

    std::string getOther(const std::string& name) const;

    void setEventPath(std::string path)
    {
        m_data_path = path;
    }

    const std::string& getEventPath() const
    {
        return m_data_path;
    }

protected:
private:
    struct EVT_FILE
    {
        std::string path;
        std::string name;
        bool embed;
        bool move;
        bool removeAfter;
    };

    std::string m_sender;
    std::string m_recipient;
    std::string m_name;
    std::string m_uid;
    std::string m_inreplyto_uid;
    std::string m_body;
    unsigned int m_timeout;
    std::string m_flags;

    time_t m_time;

    std::map<std::string, std::string> m_other;
    std::list<EVT_FILE> m_files;

    std::string m_data_path;

    static bool writePacket(SomiTCPSocket& s, const unsigned char* buf, size_t size, unsigned int ms_timeout);
};

#endif