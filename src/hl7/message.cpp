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

#include <somi/hl7/message.h>
#include <stddef.h>
#include <somi/hl7/path.h>
#include <somi/hl7/specificcharacterset.h>
#include <fstream>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "json/forwards.h"
#include "json/value.h"

namespace somi
{

namespace hl7
{

// HL7 Message
Message::Message()
{
    // создаем пустое сообщение с базовым заголовком
    add(Segment(m_config, m_config.MSH()));
}

Message::Message(std::istream& stream)
{
    if (!fromStream(stream))
        throw std::invalid_argument("Invalid HL7 message");
}

Message::Message(const Json::Value& json)
{
    if (!json.isArray())
        throw std::invalid_argument("array is required");

    auto siz = json.size();
    for (Json::ArrayIndex i = 0; i < siz; i++)
    {
        add(Segment(json[i]));
    }
}

bool Message::fromStream(std::istream& stream)
{
    std::string s;
    char buffer[4096];

    while (stream.read(buffer, sizeof(buffer)))
        s.append(buffer, sizeof(buffer));
    s.append(buffer, static_cast<size_t>(stream.gcount()));

    return set(s);
}

bool Message::toStream(std::ostream& out, [[maybe_unused]] bool mllp) const
{
    out << toString();
    return out.bad();
}

bool Message::fromFile(const std::string& path)
{
    try
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
            return false;

        std::streamsize file_size;
        file.seekg(0, std::ios::end);
        file_size = file.tellg();
        if (file_size <= 0)
            return false;

        file.seekg(0, std::ios::beg);

        std::string buffer(static_cast<size_t>(file_size), 0);
        file.read(buffer.data(), file_size);

        if (!file)
            return false;

        return set(buffer);
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool Message::toFile(const std::string& path) const
{
    try
    {
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open())
            return false;

        file << toString();
        if (!file)
            return false;
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

bool Message::seg_exists(const Path& path) const
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (path.getGroupSegmentName().has_value())
        {
            for (size_t i = 0; i < num; i++, begin_pos++)
            {
                if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
                {
                    if (gnum == 0)
                        break;
                    gnum--;
                }
            }
        }
        else
            begin_pos = path.getGroupSegmentNumber().value() - 1;
    }

    // номер искомого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // имя искомого сегмента не задано - удаляем только по номеру
    if (!path.getSegmentName().has_value())
        return Container<Segment>::exists(begin_pos + snum);

    // ищем по номеру и имени начиная от позиции группы
    for (size_t i = begin_pos; i < num; i++)
    {
        const Segment& seg = Container<Segment>::get(i);
        if (i > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (!snum--)
                return true;
        }
    }
    return false;
}

const Segment& Message::get(const Path& path) const
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (path.getGroupSegmentName().has_value())
        {
            for (size_t i = 0; i < num; i++, begin_pos++)
            {
                if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
                {
                    if (gnum == 0)
                        break;
                    gnum--;
                }
            }
        }
        else
            begin_pos = path.getGroupSegmentNumber().value() - 1;
    }

    // номер искомого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // имя искомого сегмента не задано - удаляем только по номеру
    if (!path.getSegmentName().has_value())
        return Container<Segment>::get(begin_pos + snum);

    // ищем по номеру и имени начиная от позиции группы
    for (size_t i = begin_pos; i < num; i++)
    {
        const Segment& seg = Container<Segment>::get(i);
        if (i > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (!snum--)
                return seg;
        }
    }
    throw std::out_of_range("out of range: " + path.toString());
}

Segment& Message::get(const Path& path)
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (path.getGroupSegmentName().has_value())
        {
            for (size_t i = 0; i < num; i++, begin_pos++)
            {
                if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
                {
                    if (gnum == 0)
                        break;
                    gnum--;
                }
            }
        }
        else
            begin_pos = path.getGroupSegmentNumber().value() - 1;
    }

    // номер искомого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // имя искомого сегмента не задано - удаляем только по номеру
    if (!path.getSegmentName().has_value())
        return Container<Segment>::get(begin_pos + snum);

    // ищем по номеру и имени начиная от позиции группы
    for (size_t i = begin_pos; i < num; i++)
    {
        Segment& seg = Container<Segment>::get(i);
        if (i > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (!snum--)
                return seg;
        }
    }
    throw std::out_of_range("out of range: " + path.toString());
}

Segment& Message::seg_ensure(const Path& path)
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (!path.getGroupSegmentName().has_value())
            throw std::invalid_argument("group segment name must be defined: " + path.toString());

        for (size_t i = 0; i < num; i++, begin_pos++)
        {
            if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
            {
                if (gnum == 0)
                    break;
                gnum--;
            }
        }

        // группы нет или их нехватает, будем добавлять
        for (size_t i = 0; i < gnum; i++)
        {
            add(Segment(path.getGroupSegmentName().value()));
            num++;
            if ((i + 1) < gnum)
                // нужно оставить begin_pos на последнем добавленном ключевом сегменте группы
                begin_pos++;
        }
    }

    // имя добавляемого сегмента
    if (!path.getSegmentName().has_value())
        throw std::invalid_argument("segment name must be defined: " + path.toString());

    // порядковый номер (по имени) добавляемого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // ищем по номеру и имени начиная от стартовой позиции
    size_t pos = begin_pos;
    for (; pos < num; pos++)
    {
        Segment& seg = Container<Segment>::get(pos);
        if (pos > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            // выходим за границы группы!
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (snum == 0)
                return seg;
            snum--;
        }
    }

    // этом месте pos должен указывать на точку добавления новых сегментов
    for (size_t i = 0; i <= snum; i++)
    {
        Segment& seg = Container<Segment>::insert(pos++, Segment(path.getSegmentName().value()));
        num++;
        if (i == snum)
            return seg;
    }
    throw std::invalid_argument("something went wrong: " + path.toString());
}

Segment& Message::seg_insert(const Path& path)
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (!path.getGroupSegmentName().has_value())
            throw std::invalid_argument("group segment name must be defined: " + path.toString());

        for (size_t i = 0; i < num; i++, begin_pos++)
        {
            if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
            {
                if (gnum == 0)
                    break;
                gnum--;
            }
        }

        // группы нет или их нехватает, будем добавлять
        for (size_t i = 0; i < gnum; i++)
        {
            add(Segment(path.getGroupSegmentName().value()));
            num++;
            if ((i + 1) < gnum)
                // нужно оставить begin_pos на последнем добавленном ключевом сегменте группы
                begin_pos++;
        }
    }

    // имя добавляемого сегмента
    if (!path.getSegmentName().has_value())
        throw std::invalid_argument("segment name must be defined: " + path.toString());

    // порядковый номер (по имени) добавляемого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // ищем по номеру и имени начиная от стартовой позиции
    size_t pos = begin_pos;
    for (; pos < num; pos++)
    {
        const Segment& seg = Container<Segment>::get(pos);
        if (pos > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            // выходим за границы группы!
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (snum == 0)
                return Container<Segment>::insert(pos, Segment(path.getSegmentName().value()));
            snum--;
        }
    }

    // этом месте pos должен указывать на точку добавления новых сегментов
    for (size_t i = 0; i <= snum; i++)
    {
        Segment& seg = Container<Segment>::insert(pos++, Segment(path.getSegmentName().value()));
        num++;
        if (i == snum)
            return seg;
    }
    throw std::invalid_argument("something went wrong: " + path.toString());
}

bool Message::seg_remove(const Path& path)
{
    // начальная рабочая позиция, зависит от группы, если она задана
    size_t begin_pos = 0;
    size_t num = size();

    // если указана группа находим её начало
    if (path.getGroupSegmentNumber().has_value())
    {
        size_t gnum = path.getGroupSegmentNumber().value() - 1;
        if (path.getGroupSegmentName().has_value())
        {
            for (size_t i = 0; i < num; i++, begin_pos++)
            {
                if (Container<Segment>::get(i).name() == path.getGroupSegmentName().value())
                {
                    if (gnum == 0)
                        break;
                    gnum--;
                }
            }
        }
        else
            begin_pos = path.getGroupSegmentNumber().value() - 1;
    }

    // номер искомого сегмента
    size_t snum = path.getSegmentNumber().value() - 1;

    // имя искомого сегмента не задано - удаляем только по номеру
    if (!path.getSegmentName().has_value())
        return Container<Segment>::remove(begin_pos + snum);

    // ищем по номеру и имени начиная от позиции группы
    for (size_t i = begin_pos; i < num; i++)
    {
        const Segment& seg = Container<Segment>::get(i);
        if (i > begin_pos && path.getGroupSegmentName().has_value() && seg.name() == path.getGroupSegmentName().value())
            break;
        if (seg.name() == path.getSegmentName().value())
        {
            if (!snum--)
                return Container<Segment>::remove(i);
        }
    }
    throw std::out_of_range("out of range: " + path.toString());
}

bool Message::set(const Path& path, const std::string& s) noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
        {
            clear();

            if (!m_config.fromString(s))
                return false;

            size_t pos = 0;
            auto segs = m_config.find_segment(s, pos);
            do
            {
                add(Segment(m_config, segs.first));

                if (segs.second != std::string::npos && segs.second < (s.length() - 1))
                {
                    pos = segs.second;
                    segs = m_config.find_segment(s, pos);
                }
                else
                    pos = std::string::npos;
            } while (pos != std::string::npos);

            return true;
        }

        if (!path.getFieldNumber().has_value())
        {
            seg_ensure(path).parse(m_config, s);

            return true;
        }

        if (!path.getRepetitionNumber().has_value())
        {
            seg_ensure(path).set(path.getFieldNumber().value() - 1, Field(m_config, s));

            return true;
        }

        if (!path.getComponentNumber().has_value())
        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .set(path.getRepetitionNumber().value() - 1, Repetition(m_config, s));

            return true;
        }

        if (!path.getSubComponentNumber().has_value())
        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .ensure(path.getRepetitionNumber().value() - 1)
                .set(path.getComponentNumber().value() - 1, Component(m_config, s));

            return true;
        }

        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .ensure(path.getRepetitionNumber().value() - 1)
                .ensure(path.getComponentNumber().value() - 1)
                .set(path.getSubComponentNumber().value() - 1, SubComponent(m_config, s));
        }
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

bool Message::insert(const Path& path, const std::string& s) noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
        {
            // пустой путь, добавляем все новые сегменты в конец текущего сообщения
            size_t pos = 0;
            auto segs = m_config.find_segment(s, pos);
            do
            {
                add(Segment(m_config, segs.first));

                if (segs.second != std::string::npos && segs.second < (s.length() - 1))
                {
                    pos = segs.second;
                    segs = m_config.find_segment(s, pos);
                }
                else
                    pos = std::string::npos;
            } while (pos != std::string::npos);

            return true;
        }

        if (!path.getFieldNumber().has_value())
        {
            seg_insert(path).parse(m_config, s);

            return true;
        }

        if (!path.getRepetitionNumber().has_value())
        {
            seg_ensure(path).insert(path.getFieldNumber().value() - 1, Field(m_config, s));

            return true;
        }

        if (!path.getComponentNumber().has_value())
        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .insert(path.getRepetitionNumber().value() - 1, Repetition(m_config, s));

            return true;
        }

        if (!path.getSubComponentNumber().has_value())
        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .ensure(path.getRepetitionNumber().value() - 1)
                .insert(path.getComponentNumber().value() - 1, Component(m_config, s));

            return true;
        }

        {
            seg_ensure(path)
                .ensure(path.getFieldNumber().value() - 1)
                .ensure(path.getRepetitionNumber().value() - 1)
                .ensure(path.getComponentNumber().value() - 1)
                .insert(path.getSubComponentNumber().value() - 1, SubComponent(m_config, s));
        }
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

std::string Message::toString(const MessageConfig& config, const Path& path) const noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
        {
            std::string res;

            res.reserve(length());
            size_t num = size();

            for (size_t i = 0; i < num; i++)
            {
                if (i)
                    res += config.delim_seg;

                res += Container<Segment>::get(i).toString(config);
            }
            if (num)
                res += config.delim_seg;
            return res;
        }

        const Segment& seg = get(path);

        if (!path.getFieldNumber().has_value())
            return seg.toString(config);

        const Field& field = seg.get(path.getFieldNumber().value() - 1);

        if (!path.getRepetitionNumber().has_value())
            return field.toString(config);

        const Repetition& rep = field.get(path.getRepetitionNumber().value() - 1);

        if (!path.getComponentNumber().has_value())
            return rep.toString(config);

        const Component& comp = rep.get(path.getComponentNumber().value() - 1);

        if (!path.getSubComponentNumber().has_value())
            return comp.toString(config);

        const SubComponent& subcomp = comp.get(path.getSubComponentNumber().value() - 1);

        return subcomp.toString(config);
    }
    catch (const std::exception& e)
    {
    }
    return "";
}

bool Message::remove(const Path& path) noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
        {
            clear();
            Container<Segment>::set(0, Segment(m_config, m_config.MSH()));

            return true;
        }

        if (!path.getFieldNumber().has_value())
            return seg_remove(path);

        Segment& seg = get(path);

        if (!path.getRepetitionNumber().has_value())
            return seg.remove(path.getFieldNumber().value() - 1);

        Field& field = seg.get(path.getFieldNumber().value() - 1);

        if (!path.getComponentNumber().has_value())
            return field.remove(path.getRepetitionNumber().value() - 1);

        Repetition& rep = field.get(path.getRepetitionNumber().value() - 1);

        if (!path.getSubComponentNumber().has_value())
            return rep.remove(path.getComponentNumber().value() - 1);

        Component& comp = rep.get(path.getComponentNumber().value() - 1);

        return comp.remove(path.getSubComponentNumber().value() - 1);
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool Message::exists(const Path& path) const noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
            return true;

        if (!path.getFieldNumber().has_value())
            return seg_exists(path);

        const Segment& seg = get(path);

        if (!path.getRepetitionNumber().has_value())
            return seg.exists(path.getFieldNumber().value() - 1);

        const Field& field = seg.get(path.getFieldNumber().value() - 1);

        if (!path.getComponentNumber().has_value())
            return field.exists(path.getRepetitionNumber().value() - 1);

        const Repetition& rep = field.get(path.getRepetitionNumber().value() - 1);

        if (!path.getSubComponentNumber().has_value())
            return rep.exists(path.getComponentNumber().value() - 1);

        const Component& comp = rep.get(path.getComponentNumber().value() - 1);

        return comp.exists(path.getSubComponentNumber().value() - 1);
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

size_t Message::size(const Path& path) const noexcept
{
    try
    {
        if (!path.getSegmentNumber().has_value())
            return size();

        if (!path.getFieldNumber().has_value())
            return get(path).size();

        const Segment& seg = get(path);

        if (!path.getRepetitionNumber().has_value())
            return seg.get(path.getFieldNumber().value() - 1).size();

        const Field& field = seg.get(path.getFieldNumber().value() - 1);

        if (!path.getComponentNumber().has_value())
            return field.get(path.getRepetitionNumber().value() - 1).size();

        const Repetition& rep = field.get(path.getRepetitionNumber().value() - 1);

        if (!path.getSubComponentNumber().has_value())
            return rep.get(path.getComponentNumber().value() - 1).size();

        const Component& comp = rep.get(path.getComponentNumber().value() - 1);

        return comp.exists(path.getSubComponentNumber().value() - 1) ? 1 : 0;
    }
    catch (const std::exception& e)
    {
    }
    return 0;
}

Json::Value Message::toJson() const noexcept
{
    Json::Value res = Json::arrayValue;

    size_t num = size();

    try
    {
        for (size_t i = 0; i < num; i++)
        {
            const Segment& seg = Container<Segment>::get(i);
            res.append(seg.toJson());
        }
    }
    catch (const std::exception& e)
    {
        return Json::nullValue;
    }
    return res;
}

std::string Message::getType() const
{
    return toString(Path(1, "MSH", 9));
}

// MSH-9-1
std::string Message::getMessageCode() const
{
    return toString(Path(1, "MSH", 9, 1, 1));
}

// MSH-9-2
std::string Message::getTriggerEvent() const
{
    return toString(Path(1, "MSH", 9, 1, 2));
}

// MSH-9-3
std::string Message::getMessageStructure() const
{
    return toString(Path(1, "MSH", 9, 1, 3));
}

std::string Message::getControlID() const
{
    return toString(Path(1, "MSH", 10));
}

std::string Message::getSourceCharacterSet() const
{
    return toString(Path(1, "MSH", 18));
}

const std::string& Message::getDefaultCharacterSet() const
{
    return m_default_character_set;
}

void Message::setDefaultCharacterSet(const std::string& defaultCharacterSet)
{
    m_default_character_set = defaultCharacterSet;
}

std::string Message::getCharacterSet() const
{
    if (std::string currentCharacterSet = getSourceCharacterSet(); !currentCharacterSet.empty())
    {
        return currentCharacterSet;
    }
    else if (!m_default_character_set.empty())
    {
        return m_default_character_set;
    }
    else
    {
        return "ASCII";
    }
}

Message Message::encode(const std::string& toCharacterSet) const
{
    if (toCharacterSet != "UNICODE UTF-8")
        throw std::logic_error("Conversion to [" + toCharacterSet + "] not yet implemented");

    HL7SpecificCharacterSet hL7SpecificCharacterSet(getCharacterSet());

    Message msg;

    msg.clear();
    msg.config(config());

    size_t num = size();

    for (size_t i = 0; i < num; i++)
    {
        msg.add(get(i).encode(hL7SpecificCharacterSet));
    }

    msg.set(Path(1, "MSH", 18), toCharacterSet);

    return msg;
}

// HL7 Segment
Segment::Segment(const Json::Value& json)
{
    if (!json.isArray())
        throw std::invalid_argument("array is required");

    auto size = json.size();
    for (Json::ArrayIndex i = 0; i < size; i++)
    {
        add(Field(json[i]));
    }
}

bool Segment::parse(const MessageConfig& config, const std::string& s)
{
    if (s.length() < 3)
        return false;

    name(s.substr(0, 3));
    bool msh = m_name == "MSH";

    clear();

    try
    {
        size_t fieldnum = 1;

        if (msh)
        {
            if (s.length() < 8)
                return false;

            // MSH.1 это разделитель полей
            ensure(fieldnum - 1).ensure(0).ensure(0).set(0, SubComponent(config, s.substr(3, 1)));
            fieldnum++;
        }

        size_t pos = 4;
        size_t pos2 = s.find(config.delim_field, pos);
        do
        {
            if (msh && fieldnum == 2)
            {
                // MSH.2 - прочие разделители
                ensure(fieldnum - 1)
                    .ensure(0)
                    .ensure(0)
                    .set(0, SubComponent(config, s.substr(pos, pos2 == std::string::npos ? pos2 : (pos2 - pos))));
            }
            else
            {
                add(Field(config, s.substr(pos, pos2 == std::string::npos ? pos2 : (pos2 - pos))));
            }

            if (pos2 != std::string::npos)
            {
                pos = pos2 + 1;
                pos2 = s.find(config.delim_field, pos);
            }
            else
                pos = std::string::npos;

            fieldnum++;

        } while (pos != std::string::npos);
    }
    catch (const std::exception& e)
    {
        return false;
    }
    if (msh && size() < 2)
        // MSH не может иметь меньше 2 полей
        return false;

    return true;
}

std::string Segment::toString(const MessageConfig& config) const
{
    bool msh = m_name == "MSH";
    std::string res;

    try
    {
        size_t num = size();
        res.reserve(length() + num + 4);

        res += m_name;

        if (msh)
        {
            res += config.delim_field;
            res += config.delim_comp;
            res += config.delim_rep;
            res += config.escape_sym;
            res += config.delim_subcomp;
        }

        for (size_t i = msh ? 2 : 0; i < num; i++)
        {
            res += config.delim_field;

            const Field& field = get(i);

            res += field.toString(config);
        }
    }
    catch (const std::exception& e)
    {
    }
    return res;
}

Json::Value Segment::toJson() const
{
    Json::Value r = Json::objectValue;

    size_t num = size();

    try
    {
        Json::Value fields = Json::arrayValue;
        for (size_t i = 0; i < num; i++)
        {
            const Field& field = get(i);
            fields.append(field.toJson());
        }

        r[m_name] = std::move(fields);
    }
    catch (const std::exception& e)
    {
    }
    return r;
}

Segment Segment::encode(HL7SpecificCharacterSet& textConverter) const
{
    Segment r(m_name);

    size_t num = size();

    for (size_t i = 0; i < num; i++)
    {
        r.add(get(i).encode(textConverter));
    }
    return r;
}

// HL7 FIELD
Field::Field(const Json::Value& json)
{
    if (!json.isArray())
        throw std::invalid_argument("array is required");

    auto size = json.size();
    for (Json::ArrayIndex i = 0; i < size; i++)
    {
        add(Repetition(json[i]));
    }
}

bool Field::parse(const MessageConfig& config, const std::string& s)
{
    clear();

    size_t pos = 0;
    size_t pos2 = s.find(config.delim_rep, pos);

    try
    {
        do
        {
            add(Repetition(config, s.substr(pos, pos2 == std::string::npos ? pos2 : (pos2 - pos))));

            if (pos2 != std::string::npos)
            {
                pos = pos2 + 1;
                pos2 = s.find(config.delim_rep, pos);
            }
            else
                pos = std::string::npos;
        } while (pos != std::string::npos);
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

std::string Field::toString(const MessageConfig& config) const
{
    std::string res;

    size_t num = size();
    res.reserve(length() + num);

    try
    {
        for (size_t i = 0; i < num; i++)
        {
            if (i)
                res += config.delim_rep;

            res += get(i).toString(config);
        }
    }
    catch (const std::exception& e)
    {
    }
    return res;
}

Json::Value Field::toJson() const
{
    Json::Value r = Json::arrayValue;

    size_t num = size();

    try
    {
        for (size_t i = 0; i < num; i++)
        {
            r.append(get(i).toJson());
        }
    }
    catch (const std::exception& e)
    {
    }

    return r;
}

Field Field::encode(HL7SpecificCharacterSet& textConverter) const
{
    Field r;

    size_t num = size();

    for (size_t i = 0; i < num; i++)
    {
        r.add(get(i).encode(textConverter));
    }
    return r;
}

// HL7 Field Repetition
Repetition::Repetition(const Json::Value& json)
{
    if (!json.isArray())
        throw std::invalid_argument("array is required");

    auto size = json.size();
    for (Json::ArrayIndex i = 0; i < size; i++)
    {
        add(Component(json[i]));
    }
}

bool Repetition::parse(const MessageConfig& config, const std::string& s)
{
    clear();

    size_t pos = 0;
    size_t pos2 = s.find(config.delim_comp, pos);

    try
    {
        do
        {
            add(Component(config, s.substr(pos, pos2 == std::string::npos ? pos2 : (pos2 - pos))));

            if (pos2 != std::string::npos)
            {
                pos = pos2 + 1;
                pos2 = s.find(config.delim_comp, pos);
            }
            else
                pos = std::string::npos;
        } while (pos != std::string::npos);
    }
    catch (const std::exception& e)
    {
        return false;
    }

    return true;
}

std::string Repetition::toString(const MessageConfig& config) const
{
    std::string res;

    size_t num = size();
    res.reserve(length() + num);

    try
    {
        for (size_t i = 0; i < num; i++)
        {
            if (i)
                res += config.delim_comp;

            res += get(i).toString(config);
        }
    }
    catch (const std::exception& e)
    {
    }

    return res;
}

Json::Value Repetition::toJson() const
{
    Json::Value r = Json::arrayValue;

    size_t num = size();
    try
    {
        for (size_t i = 0; i < num; i++)
        {
            r.append(get(i).toJson());
        }
    }
    catch (const std::exception& e)
    {
    }
    return r;
}

Repetition Repetition::encode(HL7SpecificCharacterSet& textConverter) const
{
    Repetition r;

    size_t num = size();

    for (size_t i = 0; i < num; i++)
    {
        r.add(get(i).encode(textConverter));
    }
    return r;
}

// HL7 Component
Component::Component(const Json::Value& json)
{
    if (!json.isArray())
        throw std::invalid_argument("array is required");

    auto size = json.size();
    for (Json::ArrayIndex i = 0; i < size; i++)
    {
        add(SubComponent(json[i]));
    }
}

bool Component::parse(const MessageConfig& config, const std::string& s)
{
    clear();

    size_t pos = 0;
    size_t pos2 = s.find(config.delim_subcomp, pos);
    try
    {
        do
        {
            SubComponent subcomp;

            add(SubComponent(config, s.substr(pos, pos2 == std::string::npos ? pos2 : (pos2 - pos))));

            if (pos2 != std::string::npos)
            {
                pos = pos2 + 1;
                pos2 = s.find(config.delim_subcomp, pos);
            }
            else
                pos = std::string::npos;
        } while (pos != std::string::npos);
    }
    catch (const std::exception& e)
    {
        return false;
    }

    return true;
}

std::string Component::toString(const MessageConfig& config) const
{
    std::string res;

    size_t num = size();
    res.reserve(length() + num);

    try
    {
        for (size_t i = 0; i < num; i++)
        {
            if (i)
                res += config.delim_subcomp;

            res += get(i).toString(config);
        }
    }
    catch (const std::exception& e)
    {
    }
    return res;
}

Json::Value Component::toJson() const
{
    Json::Value r = Json::arrayValue;

    size_t num = size();
    try
    {
        for (size_t i = 0; i < num; i++)
        {
            r.append(get(i).value());
        }
    }
    catch (const std::exception& e)
    {
    }

    return r;
}

Component Component::encode(HL7SpecificCharacterSet& textConverter) const
{
    Component r;

    size_t num = size();

    for (size_t i = 0; i < num; i++)
    {
        r.add(get(i).encode(textConverter));
    }
    return r;
}

// SubComponent
SubComponent::SubComponent(const Json::Value& json)
{
    if (!json.isString())
        throw std::invalid_argument("string is required");

    m_value = json.asString();
}

void SubComponent::parse([[maybe_unused]] const MessageConfig& config, const std::string& s)
{
    m_value = s;
}

SubComponent SubComponent::encode(HL7SpecificCharacterSet& textConverter) const
{
    return SubComponent(textConverter.encode(m_value));
}

}
}
