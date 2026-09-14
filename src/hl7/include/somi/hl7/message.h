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

#ifndef NSSOMI_HL7_MESSAGE_H
#define NSSOMI_HL7_MESSAGE_H

#include <string>
#include <vector>
#include <istream>

#include "json/json.h"

#include <somi/hl7/path.h>
#include <somi/hl7/specificcharacterset.h>

namespace somi
{

namespace hl7
{

template<typename T>
class Container
{
public:
    virtual ~Container() {}

    const T& get(size_t pos) const
    {
        if (pos >= m_items.size())
            throw std::out_of_range("out of range: " + std::to_string(pos) + " >= " + std::to_string(m_items.size()));

        return m_items[pos];
    }

    T& get(size_t pos)
    {
        if (pos >= m_items.size())
            throw std::out_of_range("out of range: " + std::to_string(pos) + " >= " + std::to_string(m_items.size()));

        return m_items[pos];
    }

    T& ensure(size_t pos)
    {
        if (pos < m_items.size())
            return m_items[pos];

        return set(pos, T());
    }

    T& add(T&& v)
    {
        m_items.push_back(std::move(v));
        return m_items.back();
    }

    T& set(size_t pos, T&& v)
    {
        if (pos >= m_items.size())
        {
            while (pos > m_items.size())
            {
                m_items.push_back(T());
            }
            m_items.push_back(std::move(v));
            return m_items[pos];
        }

        m_items[pos] = std::move(v);

        return m_items[pos];
    }

    T& insert(size_t pos, T&& v)
    {
        if (pos >= m_items.size())
            return set(pos, std::move(v));

        return *(m_items.insert(m_items.begin() + static_cast<long>(pos), std::move(v)));
    }

    bool remove(size_t pos)
    {
        if (pos >= m_items.size())
            return false;

        m_items.erase(m_items.begin() + static_cast<long>(pos));

        return true;
    }

    void clear()
    {
        m_items.clear();
    }

    bool exists(size_t pos) const
    {
        if (pos >= m_items.size())
            return false;
        return true;
    }

    size_t size() const
    {
        return m_items.size();
    }

    virtual size_t length() const
    {
        size_t l = 0;
        for (const auto& n : m_items)
        {
            if (l)
                l++;
            l += n.length();
        }
        return l;
    }


private:
    std::vector<T> m_items;
};

struct MessageConfig
{
    MessageConfig()
    {
        delim_seg = '\015';
        delim_field = '|';
        delim_comp = '^';
        delim_subcomp = '&';
        delim_rep = '~';
        escape_sym = '\\';
    }

    MessageConfig(char seg_, char field_, char rep_, char comp_, char subcomp_, char escape_sym_)
    : delim_seg(seg_)
    , delim_field(field_)
    , delim_rep(rep_)
    , delim_comp(comp_)
    , delim_subcomp(subcomp_)
    , escape_sym(escape_sym_)
    {
    }

    bool fromString(const std::string& s)
    {
        if (s.length() < 8 || strncmp(s.c_str(), "MSH", 3))
            return false;

        delim_field = s[3];
        delim_comp = s[4];
        delim_rep = s[5];
        escape_sym = s[6];
        delim_subcomp = s[7];
        return true;
    }

    std::string MSH() const
    {
        return std::string("MSH") + delim_field + delim_comp + delim_rep + escape_sym + delim_subcomp;
    }

    /*
      find segment (0a or 0d or 0d0a)
      returns pair <segment body, start position of the next segment>
    */
    std::pair<std::string, std::string::size_type> find_segment(const std::string& s, std::string::size_type pos)
    {
        size_t pos2 = s.find_first_of("\x0d\x0a", pos);
        if (pos2 == std::string::npos)
            return { s.substr(pos), pos2 };

        // 0d or 0d 0a
        if (s[pos2] == 0x0d)
        {
            if ((pos2 < (s.length() - 1)) && s[pos2 + 1] == 0x0a)
                return { s.substr(pos, pos2 - pos), pos2 + 2 };

            return { s.substr(pos, pos2 - pos), pos2 + 1 };
        }

        // 0a
        return { s.substr(pos, pos2 - pos), pos2 + 1 };
    }

    char getSegmentTerminator() const
    {
        return delim_seg;
    }

    void setSegmentTerminator(char value)
    {
        delim_seg = value;
    }

    char getFieldSeparator() const
    {
        return delim_field;
    }

    void setFieldSeparator(char value)
    {
        delim_field = value;
    }

    char getComponentSeparator() const
    {
        return delim_comp;
    }

    void setComponentSeparator(char value)
    {
        delim_comp = value;
    }

    char getSubComponentSeparator() const
    {
        return delim_subcomp;
    }

    void setSubComponentSeparator(char value)
    {
        delim_subcomp = value;
    }

    char getRepetitionSeparator() const
    {
        return delim_rep;
    }

    void setRepetitionSeparator(char value)
    {
        delim_rep = value;
    }

    char getEscapeCharacter() const
    {
        return escape_sym;
    }

    void setEscapeCharacter(char value)
    {
        escape_sym = value;
    }

    /*
      Segment Terminator (<cr>)
      Terminates a segment record. This value cannot be changed by implementors.
    */
    char delim_seg;

    /*
      Field Separator (|)
      Separates two adjacent data fields within a segment. It also separates the segment ID from the first data field in each
      segment.
    */
    char delim_field;

    /*
      Repetition Separator (~)
      Separates multiple occurrences of a field where allowed.
    */
    char delim_rep;

    /*
      Component Separator (^)
      Separates adjacent components of data fields where allowed.
    */
    char delim_comp;

    /*
      Subcomponent Separator (&)
      Separates adjacent subcomponents of data fields where allowed. If there are no subcomponents, this character may be
      omitted.
    */
    char delim_subcomp;

    /*
      Escape Character (\)
      Escape character for use with any field represented by an ST, TX or FT data type, or for use with the data (fourth)
      component of the ED data type If no escape characters are used in a message, this character may be omitted. However, it
      must be present if subcomponents are used in the message.
    */
    char escape_sym;
};

class SubComponent
{
public:
    SubComponent()
    {
    }

    SubComponent(const std::string& s) : m_value(s)
    {
    }

    SubComponent(const MessageConfig& config, const std::string& s)
    {
        parse(config, s);
    }

    explicit SubComponent(const Json::Value& json);

    void parse(const MessageConfig& config, const std::string& s);

    const std::string& toString([[maybe_unused]] const MessageConfig& config) const
    {
        return m_value;
    }

    SubComponent encode(HL7SpecificCharacterSet& textConverter) const;

    const std::string& value() const
    {
        return m_value;
    }

    std::string& value()
    {
        return m_value;
    }

    size_t length() const
    {
        return m_value.length();
    }

protected:
private:
    std::string m_value;
};

class Component : public Container<SubComponent>
{
public:
    Component()
    {
    }

    Component(const MessageConfig& config, const std::string& s)
    {
        if (!parse(config, s))
            throw std::invalid_argument("invalid component");
    }

    explicit Component(const Json::Value& json);

    bool parse(const MessageConfig& config, const std::string& s);

    std::string toString(const MessageConfig& config) const;

    Json::Value toJson() const;

    Component encode(HL7SpecificCharacterSet& textConverter) const;
};

class Repetition : public Container<Component>
{
public:
    Repetition()
    {
    }

    Repetition(const MessageConfig& config, const std::string& s)
    {
        if (!parse(config, s))
            throw std::invalid_argument("invalid field repetition");
    }

    explicit Repetition(const Json::Value& json);

    bool parse(const MessageConfig& config, const std::string& s);

    std::string toString(const MessageConfig& config) const;

    Json::Value toJson() const;

    Repetition encode(HL7SpecificCharacterSet& textConverter) const;
};

class Field : public Container<Repetition>
{
public:
    Field()
    {
    }

    Field(const MessageConfig& config, const std::string& s)
    {
        if (!parse(config, s))
            throw std::invalid_argument("invalid field");
    }

    explicit Field(const Json::Value& json);

    bool parse(const MessageConfig& config, const std::string& s);

    std::string toString(const MessageConfig& config) const;

    Json::Value toJson() const;

    Field encode(HL7SpecificCharacterSet& textConverter) const;
};

class Segment : public Container<Field>
{
public:
    Segment() : Segment(std::string("ZUN"))
    {
    }

    explicit Segment(const std::string& name) : m_name(name)
    {
    }

    explicit Segment(const MessageConfig& config, const std::string& s)
    {
        if (!parse(config, s))
            throw std::invalid_argument("invalid segment");
    }

    explicit Segment(const Json::Value& json);

    bool parse(const MessageConfig& config, const std::string& s);

    const std::string& name() const
    {
        return m_name;
    }

    void name(const std::string& value)
    {
        m_name = value;
    }

    std::string toString(const MessageConfig& config) const;

    Json::Value toJson() const;

    size_t length() const override
    {
        return Container<Field>::length() + m_name.length() + 1;
    }

    Segment encode(HL7SpecificCharacterSet& textConverter) const;

private:
    std::string m_name;
};

class Message : public Container<Segment>
{
public:
    using Container<Segment>::get;
    using Container<Segment>::size;

public:
    Message();

    // read message from stream
    Message(std::istream& stream);

    // read message from string
    Message(const std::string& s);

    Message(const Message&) = default;

    Message(Message&&) = default;

    explicit Message(const Json::Value& json);

    const Segment& get(const Path& path) const;

    Segment& get(const Path& path);

    bool set(const Path& path, const std::string& s) noexcept;

    bool set(const std::string& s) noexcept
    {
        return set(Path(), s);
    }

    bool insert(const Path& path, const std::string& s) noexcept;

    bool insert(const std::string& s) noexcept
    {
        return insert(Path(), s);
    }

    bool exists(const Path& path) const noexcept;

    size_t size(const Path& path) const noexcept;

    bool remove(const Path& path) noexcept;

    bool remove() noexcept
    {
        return remove(Path());
    }

    std::string toString(const MessageConfig& config, const Path& path) const noexcept;

    std::string toString(const MessageConfig& config) const noexcept
    {
        return toString(config, Path());
    }

    std::string toString(const Path& path) const noexcept
    {
        return toString(m_config, path);
    }

    std::string toString() const noexcept
    {
        return toString(Path());
    }

    // persistence
    bool toStream(std::ostream&, bool mllp) const;

    bool fromStream(std::istream& stream);

    bool fromFile(const std::string& path);

    bool toFile(const std::string& path) const;

    Json::Value toJson() const noexcept;

    // charSet
    std::string getSourceCharacterSet() const;

    const std::string& getDefaultCharacterSet() const;

    void setDefaultCharacterSet(const std::string& defaultCharacterSet);

    std::string getCharacterSet() const;

    Message encode(const std::string& toCharacterSet) const;

    // message properties

    // MSH-9
    std::string getType() const;

    // MSH-9-1
    std::string getMessageCode() const;

    // MSH-9-1
    std::string getTriggerEvent() const;

    // MSH-9-1
    std::string getMessageStructure() const;

    std::string getControlID() const;

    // configuration
    const MessageConfig& config() const
    {
        return m_config;
    }

    MessageConfig& config()
    {
        return m_config;
    }

    Message& config(const MessageConfig& conf)
    {
        m_config = conf;
        return *this;
    }

protected:
    bool seg_exists(const Path& path) const;

    Segment& seg_ensure(const Path& path);

    Segment& seg_insert(const Path& path);

    bool seg_remove(const Path& path);

private:
    MessageConfig m_config;
    std::string m_default_character_set;
};

}
}

#endif
