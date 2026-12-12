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

#include <somi/config.h>
#include <somi/ipcevent.h>
#include <somi/socket.h>
#include <somi/crypto/crchash.h>
#include <somi/utils/fsutils.h>
#include <somi/xmlWrite.h>
#include <somi/xmlRead.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <memory>
#include <algorithm>
#include <filesystem>
#include <cstdlib>
#include <list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif

SomiIPCEvent::SomiIPCEvent(const std::string& event_name,
    const std::string& event_uid,
    const std::string& inreplyto_uid,
    const std::string& event_body,
    const std::string& sender,
    const std::string& recipient,
    unsigned int event_timeout,
    std::string event_flags)
: m_sender(sender)
, m_recipient(recipient)
, m_name(event_name)
, m_uid(event_uid)
, m_inreplyto_uid(inreplyto_uid)
, m_body(event_body)
, m_timeout(event_timeout)
, m_flags(event_flags)
, m_time(time(0))
{
}

SomiIPCEvent::SomiIPCEvent(const SomiIPCEvent& event)
{
    *this = event;
}

SomiIPCEvent::SomiIPCEvent() : m_timeout(0), m_time(time(0))
{
}

SomiIPCEvent::~SomiIPCEvent()
{
}

SomiIPCEvent& SomiIPCEvent::operator=(const SomiIPCEvent& that)
{
    m_sender = that.m_sender;
    m_recipient = that.m_recipient;
    m_name = that.m_name;
    m_uid = that.m_uid;
    m_inreplyto_uid = that.m_inreplyto_uid;
    m_body = that.m_body;
    m_timeout = that.m_timeout;
    m_flags = that.m_flags;
    m_time = that.m_time;
    m_data_path = that.m_data_path;

    auto vfirst = that.m_files.begin();
    auto vend = that.m_files.end();
    while (vfirst != vend)
    {
        m_files.push_back(*vfirst);
        ++vfirst;
    }

    m_other = that.m_other;

    return *this;
}

void SomiIPCEvent::clear()
{
    m_sender = "";
    m_recipient = "";
    m_name = "";
    m_uid = "";
    m_inreplyto_uid = "";
    m_body = "";
    m_timeout = 0;
    m_flags = "";
    m_time = 0;

    m_other.clear();
    m_files.clear();
}

const std::string& SomiIPCEvent::getSender() const
{
    return m_sender;
}

void SomiIPCEvent::setSender(const std::string& sender)
{
    m_sender = sender;
}

const std::string& SomiIPCEvent::getRecipient() const
{
    return m_recipient;
}

void SomiIPCEvent::setRecipient(const std::string& value)
{
    m_recipient = value;
}

const std::string& SomiIPCEvent::getName() const
{
    return m_name;
}

void SomiIPCEvent::setName(const std::string& value)
{
    m_name = value;
}

const std::string& SomiIPCEvent::getUid() const
{
    return m_uid;
}

void SomiIPCEvent::setUid(const std::string& value)
{
    m_uid = value;
}

const std::string& SomiIPCEvent::getInReplyToUid() const
{
    return m_inreplyto_uid;
}

void SomiIPCEvent::setInReplyToUid(const std::string& value)
{
    m_inreplyto_uid = value;
}

const std::string& SomiIPCEvent::getBody() const
{
    return m_body;
}

void SomiIPCEvent::setBody(const std::string& value)
{
    m_body = value;
}

unsigned int SomiIPCEvent::getTimeout() const
{
    return m_timeout;
}

void SomiIPCEvent::setTimeout(unsigned int value)
{
    m_timeout = value;
}

const std::string& SomiIPCEvent::getFlags() const
{
    return m_flags;
}

void SomiIPCEvent::setFlags(const std::string& value)
{
    m_flags = value;
}

std::string SomiIPCEvent::getInfo() const
{
    std::string info = "Event '";

    info += m_name + "::" + m_uid + "::" + m_inreplyto_uid + "::" + m_recipient + "::" + std::to_string(m_timeout)
        + "::" + m_flags + "::" + m_body + "::" + "'";

    auto it = m_other.begin();

    for (; it != m_other.end(); it++)
    {
        info += "::" + (*it).first + "=" + (*it).second;
    }

    return info;
}

bool SomiIPCEvent::readPacket(SomiTCPSocket& s, unsigned char*& buf, size_t& size, unsigned int ms_timeout)
{
    struct
    {
        uint32_t magic;
        uint32_t size;
        uint32_t crc;
    } packet_header;

    if (!s.readBuf(reinterpret_cast<unsigned char*>(&packet_header), sizeof(packet_header), ms_timeout))
        return false;

    if (packet_header.magic != 0xF00D4ADE)
        return false;

    buf = reinterpret_cast<unsigned char*>(std::malloc(packet_header.size));
    if (!buf)
        return false;

    if (!s.readBuf(buf, packet_header.size, ms_timeout))
        return false;

    if (!packet_header.size)
        return false;

    CRC32Hash crc;

    crc.Reset();
    crc.Update(buf, packet_header.size);

    if (packet_header.crc != crc.Evaluate())
        return false;

    size = packet_header.size;

    return true;
}

bool SomiIPCEvent::writePacket(SomiTCPSocket& s, const unsigned char* buf, size_t size, unsigned int ms_timeout)
{
    struct
    {
        uint32_t magic;
        uint32_t size;
        uint32_t crc;
    } packet_header;

    packet_header.magic = 0xF00D4ADE;
    packet_header.size = static_cast<uint32_t>(size);

    CRC32Hash crc;

    crc.Reset();
    crc.Update(buf, size);
    packet_header.crc = crc.Evaluate();

    if (!s.writeBuf(reinterpret_cast<unsigned char*>(&packet_header), sizeof(packet_header), ms_timeout))
        return false;

    return s.writeBuf(buf, size, ms_timeout);
}

#define EVENT_PACKET_READ_STRING(variable, head, tail)                                                      \
    {                                                                                                       \
        if ((head + 4) > tail || (head + *(reinterpret_cast<uint32_t*>(head)) + 4) > tail)                  \
            return false;                                                                                   \
        if (*(reinterpret_cast<uint32_t*>(head)))                                                           \
        {                                                                                                   \
            variable.assign(reinterpret_cast<const char*>(head + 4), *(reinterpret_cast<uint32_t*>(head))); \
        }                                                                                                   \
        else                                                                                                \
        {                                                                                                   \
            variable.clear();                                                                               \
        }                                                                                                   \
        head += 4 + *(reinterpret_cast<uint32_t*>(head));                                                   \
    }

#define EVENT_PACKET_READ_UINT(variable, head, tail)     \
    {                                                    \
        if ((head + 4) > tail)                           \
            return false;                                \
        variable = *(reinterpret_cast<uint32_t*>(head)); \
        head += 4;                                       \
    }

bool SomiIPCEvent::parsePacket(unsigned char* packet, size_t size)
{
    uint32_t version = 0;
    unsigned char* cur_byte = packet;
    const unsigned char* limit = packet + size;

    EVENT_PACKET_READ_UINT(version, cur_byte, limit);

    if (version == 2)
    {
        EVENT_PACKET_READ_STRING(m_uid, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_inreplyto_uid, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_name, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_sender, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_recipient, cur_byte, limit);
        EVENT_PACKET_READ_UINT(m_timeout, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_flags, cur_byte, limit);
        EVENT_PACKET_READ_STRING(m_body, cur_byte, limit);

        unsigned int num_other_fields = 0;
        EVENT_PACKET_READ_UINT(num_other_fields, cur_byte, limit);

        for (; num_other_fields > 0; num_other_fields--)
        {
            std::string name, value;

            EVENT_PACKET_READ_STRING(name, cur_byte, limit);
            EVENT_PACKET_READ_STRING(value, cur_byte, limit);

            m_other[name] = value;
        }
    }
    else
    {
        return false;
    }

    return true;
}

bool SomiIPCEvent::read(SomiTCPSocket& s, unsigned int ms_timeout)
{
    unsigned char* packet = NULL;
    size_t packet_size = 0;

    if (!readPacket(s, packet, packet_size, ms_timeout))
    {
        if (packet)
            std::free(packet);
        return false;
    }

    std::unique_ptr<unsigned char, decltype(std::free)*> t_pkt{ packet, std::free };

    return parsePacket(t_pkt.get(), packet_size);
}

#define EVENT_PACKET_WRITE_STRING(variable, head, tail)                                  \
    {                                                                                    \
        if ((head + 4 + variable.length()) > tail)                                       \
            return false;                                                                \
        *(reinterpret_cast<uint32_t*>(head)) = static_cast<uint32_t>(variable.length()); \
        if (variable.length())                                                           \
        {                                                                                \
            memcpy(head + 4, variable.c_str(), variable.length());                       \
        }                                                                                \
        head += 4 + variable.length();                                                   \
    }

#define EVENT_PACKET_WRITE_UINT(variable, head, tail)    \
    {                                                    \
        if ((head + 4) > tail)                           \
            return false;                                \
        *(reinterpret_cast<uint32_t*>(head)) = variable; \
        head += 4;                                       \
    }

bool SomiIPCEvent::unparsePacket(std::vector<unsigned char>& packet) const
{
    uint32_t version = 2;
    size_t size = 0;

    size += 4;
    size += 4 + m_uid.length();
    size += 4 + m_inreplyto_uid.length();
    size += 4 + m_name.length();
    size += 4 + m_sender.length();
    size += 4 + m_recipient.length();
    size += 4;
    size += 4 + m_flags.length();
    size += 4 + m_body.length();
    size += 4;

    for (auto it = m_other.cbegin(); it != m_other.cend(); it++)
    {
        size += 4 + it->first.length();
        size += 4 + it->second.length();
    }

    packet.resize(size);
    if (packet.size() != size)
        return false;

    unsigned char* head = packet.data();
    const unsigned char* tail = head + size;

    EVENT_PACKET_WRITE_UINT(version, head, tail);
    EVENT_PACKET_WRITE_STRING(m_uid, head, tail);
    EVENT_PACKET_WRITE_STRING(m_inreplyto_uid, head, tail);
    EVENT_PACKET_WRITE_STRING(m_name, head, tail);
    EVENT_PACKET_WRITE_STRING(m_sender, head, tail);
    EVENT_PACKET_WRITE_STRING(m_recipient, head, tail);
    EVENT_PACKET_WRITE_UINT(m_timeout, head, tail);
    EVENT_PACKET_WRITE_STRING(m_flags, head, tail);
    EVENT_PACKET_WRITE_STRING(m_body, head, tail);

    EVENT_PACKET_WRITE_UINT(static_cast<uint32_t>(m_other.size()), head, tail);

    for (auto it = m_other.cbegin(); it != m_other.cend(); it++)
    {
        EVENT_PACKET_WRITE_STRING(it->first, head, tail);
        EVENT_PACKET_WRITE_STRING(it->second, head, tail);
    }
    return true;
}

bool SomiIPCEvent::write(SomiTCPSocket& s, unsigned int ms_timeout) const
{
    std::vector<unsigned char> packet;

    if (!unparsePacket(packet))
        return false;

    return writePacket(s, packet.data(), packet.size(), ms_timeout);
}

// store ipc event to existing file system folder
bool SomiIPCEvent::store(std::string path)
{
    char buf[64];
    std::string hdrFilePath;

    m_data_path = somi::fsutil::trimPathDelimiter(path);

    path += std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(path) && !somi::fsutil::makeDirectory(path))
    {
        return false;
    }

    hdrFilePath = path + "event.xml";

    XmlNewDocument doc;

    if (!doc)
    {
        return false;
    }
    XmlNewNodePtr root = doc.addNode("somi");

    if (!root)
    {
        return false;
    }

    root->setAttribute("type", "event");

    XmlNewNodePtr event = root->addNode("event");

    XmlNewNodePtr hdr = event->addNode("header");

    sprintf(buf, "%lld", static_cast<long long>(m_time));
    hdr->addNode("created", buf);
    hdr->addNode("uid", getUid().c_str());
    hdr->addNode("in-reply-to-uid", m_inreplyto_uid);
    hdr->addNode("name", m_name);
    hdr->addNode("sender", m_sender);
    hdr->addNode("recipient", m_recipient);
    hdr->addNode("flags", m_flags);

    sprintf(buf, "%u", m_timeout);
    hdr->addNode("timeout", buf);

    auto num_other_fields = m_other.size();

    if (num_other_fields)
    {
        auto it = m_other.begin();

        XmlNewNodePtr prm = event->addNode("params");

        for (; it != m_other.end(); it++)
        {
            prm->addNode((*it).first, (*it).second);
        }
    }

    XmlNewNodePtr files = event->addNode("files");

    auto ev_iter = m_files.begin();
    auto ev_last = m_files.end();

    while (ev_iter != ev_last)
    {
        std::string dataFilePath;

        if ((*ev_iter).embed)
        {
            dataFilePath = path + (*ev_iter).name;
            somi::fsutil::copyFile((*ev_iter).path, dataFilePath, true);
            if ((*ev_iter).move)
            {
                ::unlink((*ev_iter).path.c_str());
            }
        }
        else
        {
            dataFilePath = (*ev_iter).path;
        }

        XmlNewNodePtr file = files->addNode("file", dataFilePath);
        file->setAttribute("name", (*ev_iter).name.c_str());
        file->setAttribute("remove", (*ev_iter).removeAfter ? "yes" : "no");

        ++ev_iter;
    }

    if (!doc.saveWellFormatted(hdrFilePath))
        return false;

    FILE* f = fopen((path + "body").c_str(), "w");
    if (!f)
        return false;

    // TODO: add fwrite result. If fwrite(...) != m_body.length() then error
    fwrite(m_body.c_str(), 1, m_body.length(), f);
    fclose(f);

    return true;
}

bool SomiIPCEvent::read(std::string path)
{
    m_data_path.clear();

    std::string fileName = somi::fsutil::trimPathDelimiter(path) + std::filesystem::path::preferred_separator + "event.xml";

    if (!somi::fsutil::pathExists(fileName))
    {
        return true;
    }

    XmlDocument doc(fileName.c_str());

    if (doc)
    {
        XmlNode root(doc);
        if (root && root.isName("somi"))
        {
            XmlNode event = root.firstChild();

            if (event && event.isName("event"))
            {
                XmlNode h = event.getChildByName("header");
                if (!h)
                    return false;
                XmlNode n = h.getChildByName("created");
                if (n)
                {
#ifdef _MSC_VER
                    m_time = _atoi64(n.getString().c_str());
#else
                    m_time = strtoll(n.getString().c_str(), NULL, 10);
#endif
                }
                n = h.getChildByName("uid");
                if (n)
                {
                    m_uid = n.getString().c_str();
                }
                n = h.getChildByName("name");
                if (n)
                {
                    m_name = n.getString().c_str();
                }
                n = h.getChildByName("sender");
                if (n)
                {
                    m_sender = n.getString().c_str();
                }
                n = h.getChildByName("recipient");
                if (n)
                {
                    m_recipient = n.getString().c_str();
                }
                n = h.getChildByName("flags");
                if (n)
                {
                    m_flags = n.getString().c_str();
                }
                n = h.getChildByName("in-reply-to-uid");
                if (n)
                {
                    m_inreplyto_uid = n.getString().c_str();
                }
                n = h.getChildByName("timeout");
                if (n)
                {
                    m_timeout = static_cast<unsigned int>(std::max(0, atoi(n.getString().c_str())));
                }
            }
            else
                return false;

            XmlNode p = event.getChildByName("params");
            if (p)
            {
                XmlNode n = p.firstChild();
                if (n)
                {
                    do
                    {
                        std::string name = n.getName();
                        std::string value = n.getString().c_str();

                        addOther(name, value);
                    } while ((n = n.nextSibling()));
                }
            }

            XmlNode f = event.getChildByName("files");
            if (f)
            {
                XmlNode n = f.firstChild();
                if (n)
                {
                    do
                    {
                        if (n.isName("file"))
                        {
                            std::string name = n.getAttribute("name").c_str();
                            bool remove_flag = n.getAttribute("remove") == "yes";

                            addFile(n.getString(), name, false, false, remove_flag);
                        }
                    } while ((n = n.nextSibling()));
                }
            }
        }
        else
            return false;
    }
    else
        return false;

    fileName = path + std::filesystem::path::preferred_separator + "body";

    m_body.clear();

    if (somi::fsutil::pathExists(fileName))
    {
        FILE* fin = fopen(fileName.c_str(), "r");
        if (!fin)
            return false;

        char buf[4096];

        size_t avail;
        do
        {
            avail = fread(buf, 1, sizeof(buf), fin);
            if (avail > 0)
            {
                m_body.append(buf, avail);
            }
        } while (avail == sizeof(buf));

        fclose(fin);
    }

    m_data_path = path;

    return true;
}

bool SomiIPCEvent::remove() const
{
    if (!m_uid.length() || !m_data_path.length())
        return false;

    if (somi::fsutil::pathExists(m_data_path))
    {
        return somi::fsutil::removeFileDir(m_data_path);
    }

    return true;
}

bool SomiIPCEvent::addFile(std::string path, std::string name, bool embed, bool move, bool removeAfter)
{
    SomiIPCEvent::EVT_FILE file;

    file.path = path;
    file.name = name;
    file.embed = embed;
    file.move = move;
    file.removeAfter = removeAfter;

    m_files.push_back(file);

    return true;
}

bool SomiIPCEvent::getFilePath(std::string name, std::string& path) const
{
    if (m_data_path.length())
    {
        std::string file_path = m_data_path + std::filesystem::path::preferred_separator + name;
        if (somi::fsutil::pathExists(file_path))
        {
            path = file_path;
            return true;
        }
    }

    const auto find_it = std::find_if(m_files.cbegin(),
        m_files.cend(),
        [&name](const auto& n)
        {
            return n.name == name;
        });

    if (find_it != m_files.cend())
    {
        path = find_it->path;
        return true;
    }

    return false;
}

void SomiIPCEvent::addOther(const std::string& name, const std::string& value)
{
    m_other[name] = value;
}

std::string SomiIPCEvent::getOther(const std::string& name) const
{
    const auto it = m_other.find(name);

    if (it == m_other.end())
        return "";

    return (*it).second;
}
