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

#ifndef NSSOMI_ADDRESS_H
#define NSSOMI_ADDRESS_H

#include <somi/net/cidr.h>
#include <somi/utils/urlstring.h>
#include <string>
#include <string_view>
#include <charconv>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <concepts>
#include <cctype>
#include <cstddef>
#include <system_error>
#include <utility>

#ifdef _MSC_VER
#ifdef s_host
#undef s_host
#endif
#endif

namespace somi
{

namespace net
{

/** Class representing a minimal part of the URI
 */

class Component
{
public:
    Component(){};

    Component(std::string_view s) : m_component(s)
    {
    }

    virtual ~Component()
    {
    }

    /** return a text representation of the component
     * @return std::string
     */
    virtual std::string toString() const
    {
        return m_component;
    }

    /** compares this component with the given component
     * @return true if component values are equal, false otherwise
     */
    bool matches(const Component& that) const
    {
        return m_component == that.component();
    }

    /// returns the string component value
    const std::string& component() const
    {
        return m_component;
    }

    /** validates that the component is not 'any' or 'unknown' or some other pattern
     * @return true if component is 'defined', false otherwise
     */
    virtual bool defined() const
    {
        return false;
    }

    operator std::string() const
    {
        return toString();
    }

protected:
    std::string m_component;

private:
};

/** Scheme class represents the schema part of the URI
 */

class Scheme : public Component
{
public:
    /// schema types
    enum class Type
    {
        unknown,
        any,
        tcp,
        unix,
        file,
        config,
        http,
        https,
        ws,
        wsunix,
        wss,
        anydicom,
        anydicomnet,
        dicom,
        dicoms,
        anydicomweb,
        dicomweb,
        dicomwebs,
        anyhl7net,
        hl7,
        hl7s,
        fhir,
        fhirs,
        gch,
        gcs,
        s3,
        aws_s3
    };

    Scheme() : Component(), m_type(Type::unknown)
    {
    }

    Scheme(std::string_view s) : Component(s)
    {
        auto i = m_types.find(s);
        if (i != m_types.end())
        {
            m_type = i->second;
        }
        else
            m_type = Type::unknown;
    }

    Scheme(const std::string& s, Type t) : Component(s), m_type(t)
    {
    }

    Scheme(Type t) : Component(), m_type(t)
    {
        m_component = Scheme::toString();
    }

    Type typeof() const
    {
        return m_type;
    }

    bool isSecure() const
    {
        switch (m_type)
        {
            case Type::https:
            case Type::wss:
            case Type::dicoms:
            case Type::dicomwebs:
            case Type::hl7s:
            case Type::fhirs:
            case Type::gcs:
            case Type::gch:
            case Type::s3:
                return true;
            default:
                return false;
        }

        return false;
    }

    bool isAddress() const
    {
        switch (m_type)
        {
            case Type::https:
            case Type::dicoms:
            case Type::dicomwebs:
            case Type::hl7s:
            case Type::fhirs:
            case Type::gcs:
            case Type::gch:
            case Type::http:
            case Type::ws:
            case Type::wsunix:
            case Type::wss:
            case Type::dicom:
            case Type::dicomweb:
            case Type::hl7:
            case Type::fhir:
            case Type::file:
            case Type::aws_s3:
            case Type::s3:
            case Type::tcp:
            case Type::unix:
                return true;
            case Type::unknown:
            case Type::any:
            case Type::anydicom:
            case Type::anydicomnet:
            case Type::anydicomweb:
            case Type::anyhl7net:
            case Type::config:
                return false;
        }

        return false;
    }

    bool defined() const override
    {
        return (m_type != Type::unknown && m_type != Type::any);
    }

    std::string toString() const override
    {
        std::string s;

        using namespace std::string_literals;

        switch (m_type)
        {
            case Type::https:
                s = "https"s;
                break;
            case Type::dicoms:
                s = "dicoms"s;
                break;
            case Type::dicomwebs:
                s = "dicomwebs"s;
                break;
            case Type::hl7s:
                s = "hl7s"s;
                break;
            case Type::fhirs:
                s = "fhirs"s;
                break;
            case Type::gcs:
                s = "gcs"s;
                break;
            case Type::gch:
                s = "gch"s;
                break;
            case Type::unknown:
                s = "unknown"s;
                break;
            case Type::any:
                s = "*"s;
                break;
            case Type::anydicom:
                s = "anydicom"s;
                break;
            case Type::anydicomnet:
                s = "anydicomnet"s;
                break;
            case Type::anydicomweb:
                s = "anydicomweb"s;
                break;
            case Type::anyhl7net:
                s = "anyhl7net"s;
                break;
            case Type::http:
                s = "http"s;
                break;
            case Type::dicom:
                s = "dicom"s;
                break;
            case Type::dicomweb:
                s = "dicomweb"s;
                break;
            case Type::hl7:
                s = "hl7"s;
                break;
            case Type::fhir:
                s = "fhir"s;
                break;
            case Type::file:
                s = "file"s;
                break;
            case Type::s3:
                s = "s3"s;
                break;
            case Type::config:
                s = "config"s;
                break;
            case Type::aws_s3:
                s = "aws-s3"s;
                break;
            case Type::tcp:
                s = "tcp"s;
                break;
            case Type::unix:
                s = "unix"s;
                break;
            case Type::ws:
                s = "ws"s;
                break;
            case Type::wsunix:
                s = "ws+unix"s;
                break;
            case Type::wss:
                s = "wss"s;
                break;
        }

        return s;
    }

    bool matches(const Scheme& that) const
    {
        switch (m_type)
        {
            case Type::anydicom:
                if (that.m_type == Type::dicom || that.m_type == Type::dicoms || that.m_type == Type::dicomweb
                    || that.m_type == Type::dicomwebs)
                    return true;
                break;
            case Type::anydicomnet:
                if (that.m_type == Type::dicom || that.m_type == Type::dicoms)
                    return true;
                break;
            case Type::anydicomweb:
                if (that.m_type == Type::dicomweb || that.m_type == Type::dicomwebs)
                    return true;
                break;
            case Type::anyhl7net:
                if (that.m_type == Type::hl7 || that.m_type == Type::hl7s)
                    return true;
                break;
            default:
                break;
        }

        switch (that.m_type)
        {
            case Type::anydicom:
                if (m_type == Type::dicom || m_type == Type::dicoms || m_type == Type::dicomweb || m_type == Type::dicomwebs)
                    return true;
                break;
            case Type::anydicomnet:
                if (m_type == Type::dicom || m_type == Type::dicoms)
                    return true;
                break;
            case Type::anydicomweb:
                if (m_type == Type::dicomweb || m_type == Type::dicomwebs)
                    return true;
                break;
            case Type::anyhl7net:
                if (m_type == Type::hl7 || m_type == Type::hl7s)
                    return true;
                break;
            default:
                break;
        }

        return (m_type != Type::unknown && that.m_type != Type::unknown)
            && (m_type == that.m_type || m_type == Type::any || that.m_type == Type::any);
    }

    bool operator==(const Scheme& that) const
    {
        return m_type == that.m_type;
    }

protected:
private:
    Type m_type;

    static const std::unordered_map<std::string_view, Type> m_types;
};

constexpr bool has_ipv4_mapped_prefix(std::string_view ip) noexcept
{
    constexpr std::string_view prefix = "::ffff:";

    if (ip.length() < prefix.length())
        return false;

    auto start_part = ip.substr(0, prefix.length());

    return std::equal(start_part.begin(),
        start_part.end(),
        prefix.begin(),
        [](char input, char target) noexcept
        {
            return input == target || (input | 0x20) == target;
        });
}

class Host : public Component
{
public:
    enum class Type
    {
        unknown,
        any,
        anyknown,
        hostname,
        ipv4,
        ipv6,
        cidr
    };

    Host() : Component(), m_type(Type::unknown)
    {
    }

    Host(Type t) : Component(), m_type(t)
    {
        switch (m_type)
        {
            case Type::any:
                m_component = "*";
                break;
            case Type::anyknown:
                m_component = "**";
                break;
            default:
                break;
        }
    }

    Host(std::string_view host) : Component(host)
    {
        using namespace std::string_view_literals;

        std::string_view component{ m_component };

        if (host.length())
        {
            if (host == "*"sv)
            {
                m_type = Type::any;
            }
            else if (host == "**"sv)
            {
                m_type = Type::anyknown;
            }
            else if (host == "[::]"sv)
            {
                m_type = Type::ipv6;
            }
            else
            {
                int digits = 0, hex = 0, dots = 0, brs = 0, colons = 0, slash = 0, other = 0;

                // very rough detection
                for (const auto& ch : component)
                {
                    if (isdigit(ch))
                    {
                        digits++;
                    }
                    else if (ch == '.')
                    {
                        dots++;
                    }
                    else if (ch == ':')
                    {
                        colons++;
                    }
                    else if (ch == '/')
                    {
                        slash++;
                    }
                    else if (ch == '[' || ch == ']')
                    {
                        brs++;
                    }
                    else
                    {
                        char uc = static_cast<char>(std::toupper(ch));
                        if (uc >= 'A' && uc <= 'F')
                            hex++;
                        else
                            other++;
                    }
                }

                if (brs >= 2 && component.length() > 8)
                {
                    // обрабатываем случай с гибридным IPv4/IPv6 адресом имеющим префикс ::ffff:
                    std::string_view hyb_ipv4 = component.substr(1, component.length() - 2);
                    if (has_ipv4_mapped_prefix(hyb_ipv4))
                    {
                        // да, это гибридный адрес конвертируем в обычный IPv4
                        component = hyb_ipv4.substr(7);
                        // корректируем статистику состава
                        brs -= 2;
                        hex -= 4;
                        colons -= 3;
                    }
                }

                if (brs)
                {
                    // [xxxxxxx{/yy}]
                    // ipv6 or cidr
                    // we allow inversion only for networks "!172.16.0.0/16" or "!2001:db8::/124"
                    if (slash)
                    {
                        // cidr ?
                        if ((!other || (component.length() > 2 && component[1] == '!')) && !hex && digits && dots && !colons)
                        {
                            if (m_mask.parse(component.substr(1, component.length() - 2)))
                            {
                                // ipv4 cidr
                                m_type = Type::cidr;
                            }
                            else
                                m_type = Type::unknown;
                        }
                        else if ((!other || (component.length() > 2 && component[1] == '!')) && (hex || digits) && !dots
                            && colons)
                        {
                            if (m_mask.parse(component.substr(1, component.length() - 2)))
                            {
                                // ipv6 cidr
                                m_type = Type::cidr;
                            }
                            else
                                m_type = Type::unknown;
                        }
                        else
                            m_type = Type::unknown;
                    }
                    else
                    {
                        if (!other && (hex || digits || dots) && colons)
                        {
                            // ipv6
                            if (m_mask.parse(component.substr(1, component.length() - 2)))
                            {
                                m_type = Type::ipv6;
                            }
                            else
                                m_type = Type::unknown;
                        }
                        else
                            m_type = Type::unknown;
                    }
                }
                else
                {
                    // ipv4 or hostname

                    if (!other && !hex && !colons && !slash && digits && dots)
                    {
                        if (m_mask.parse(component))
                        {
                            m_type = Type::ipv4;
                        }
                        else
                            m_type = Type::unknown;
                    }
                    else
                        m_type = Type::hostname;
                }
            }
        }
        else
            m_type = Type::unknown;
    }

    Type typeof() const
    {
        return m_type;
    }

    std::string tcp_address() const
    {
        switch (m_type)
        {
            case Type::ipv4:
                return toString();
            case Type::ipv6:
            {
                std::string s = toString();
                if (s.length() >= 2 && s[0] == '[')
                {
                    s = s.substr(1, s.length() - 2);
                }
                return s;
            }
            default:
                return "";
        }
    }

    std::string tcp_hostname() const
    {
        switch (m_type)
        {
            case Type::hostname:
                return toString();
            case Type::ipv4:
                return toString();
            case Type::ipv6:
            {
                std::string s = toString();
                if (s.length() >= 2 && s[0] == '[')
                {
                    s = s.substr(1, s.length() - 2);
                }
                return s;
            }
            default:
                return "";
        }
    }

    bool defined() const override
    {
        return (m_type != Type::unknown && m_type != Type::any && m_type != Type::anyknown);
    }

    bool matches(const Host& that) const
    {
        switch (m_type)
        {
            case Type::unknown:
                return false;
            case Type::any:
            case Type::anyknown:
                return that.typeof() != Type::unknown;
            case Type::hostname:
                return (that.typeof() != Type::unknown)
                    && (that.typeof() == Type::any || that.typeof() == Type::anyknown || toString() == that.toString());
            case Type::ipv4:
            case Type::ipv6:
                if (that.typeof() == Type::unknown)
                    return false;
                if (that.typeof() == Type::any || that.typeof() == Type::anyknown)
                    return true;
                if (that.typeof() == Type::cidr || that.typeof() == Type::ipv4 || that.typeof() == Type::ipv6)
                    return m_mask.contains(that.m_mask);
                return toString() == that.toString();
            case Type::cidr:
                if (that.typeof() == Type::unknown)
                    return false;
                if (that.typeof() == Type::any || that.typeof() == Type::anyknown)
                    return true;
                if (that.typeof() == Type::cidr || that.typeof() == Type::ipv4 || that.typeof() == Type::ipv6)
                    return m_mask.contains(that.m_mask);
                return false;
        }
        return false;
    }

    bool operator==(const Host& that) const
    {
        return m_type == that.m_type && toString() == that.toString();
    }

protected:
private:
    Type m_type;
    CIDR m_mask;
};

class Port : public Component
{
public:
    enum class Type
    {
        unknown,
        any,
        defined
    };

    Port() : Component()
    {
    }

    Port(Type t) : Component(), m_type(t)
    {
        using namespace std::string_literals;

        switch (m_type)
        {
            case Type::any:
                m_component = "*"s;
                m_tcp_port = -1;
                break;
            default:
                m_tcp_port = -1;
        }
    }

    Port(int port) : Component()
    {
        using namespace std::string_literals;

        if (port < 0)
        {
            m_type = Type::any;
            m_component = "*"s;
        }
        else
        {
            m_type = Type::defined;
            m_tcp_port = port;
            m_component = std::to_string(m_tcp_port);
        }
    }

    Port(std::string_view s) : Component(s)
    {
        using namespace std::string_view_literals;

        if (s.empty())
        {
            m_type = Type::unknown;
        }
        else if (s == "*"sv)
        {
            m_type = Type::any;
        }
        else
        {
            int r = -1;
            auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), r);
            if (ec == std::errc() && r >= 0 && r < 65536)
            {
                m_type = Type::defined;
                m_tcp_port = r;
            }
            else
                m_type = Type::unknown;
        }
    }

    int tcp_port() const
    {
        switch (m_type)
        {
            case Type::defined:
                return m_tcp_port;
            default:
                return -1;
        }
    }

    Type typeof() const
    {
        return m_type;
    }

    bool ephemeral() const
    {
        return m_ephemeral;
    }

    Port& ephemeral(bool value)
    {
        m_ephemeral = value;
        return *this;
    }

    bool defined() const override
    {
        return (m_type != Type::unknown && m_type != Type::any);
    }

    bool matches(const Port& that) const
    {
        if (m_type == Type::unknown)
            // если наш порт не задан или эфемерный то всё равно какой порт у той стороны
            return true;

        return that.m_type != Type::unknown
            && ((m_type == Type::any || that.m_type == Type::any) || (m_ephemeral || that.m_ephemeral)
                || m_tcp_port == that.m_tcp_port);
    }

    bool operator==(const Port& that) const
    {
        return m_type == that.m_type && m_tcp_port == that.m_tcp_port && m_ephemeral == that.m_ephemeral;
    }

protected:
private:
    Type m_type = Type::unknown;
    int m_tcp_port = -1;
    bool m_ephemeral = false;
};

class Path : public Component
{
public:
    enum class Type
    {
        unknown,
        any,
        anyknown,
        defined
    };

    Path() : Component(), m_type(Type::unknown)
    {
    }

    Path(const std::string& s) : Component(s)
    {
        using namespace std::string_literals;

        std::string::size_type pos1 = 0;
        if (s.length() && s[0] == '/')
            pos1++;
        while (pos1 != std::string::npos)
        {
            std::string::size_type pos2 = s.find('/', pos1);

            if (pos2 == std::string::npos)
            {
                if (m_path_components.size() != 0 || pos1 != s.length())
                    m_path_components.push_back(s.substr(pos1));
                pos1 = std::string::npos;
            }
            else
            {
                m_path_components.push_back(s.substr(pos1, pos2 - pos1));
                pos1 = pos2 + 1;
                if (pos1 >= s.length())
                    pos1 = std::string::npos;
            }
        }

        if (m_path_components.size() == 1)
        {
            if (m_path_components[0] == "*"s)
            {
                m_type = Type::any;
            }
            else if (m_path_components[0] == "**"s)
            {
                m_type = Type::anyknown;
            }
            else
                m_type = Type::defined;
        }
        else if (m_path_components.size() > 1)
        {
            m_type = Type::defined;
        }
        else
            m_type = Type::unknown;
    }

    bool defined() const override
    {
        return (m_type != Type::unknown && m_type != Type::any && m_type != Type::anyknown);
    }

    size_t size() const
    {
        if (m_type == Type::any)
            return 1;

        if (m_type == Type::anyknown)
            return 1;

        return m_path_components.size();
    }

    const std::vector<std::string>& components() const
    {
        return m_path_components;
    }

    bool matches(const Path& that) const
    {
        return (m_type == Type::unknown && that.m_type == Type::unknown)
            || ((m_type != Type::unknown && that.m_type != Type::unknown)
                && ((m_type == Type::any || that.m_type == Type::any || m_type == Type::anyknown
                        || that.m_type == Type::anyknown)
                    || m_path_components == that.m_path_components));
    }

    Type typeof() const
    {
        return m_type;
    }

    const std::string& aetitle() const
    {
        if (m_type == Type::any)
            return m_component;

        if (m_type == Type::anyknown)
            return m_component;

        return m_path_components.size() == 0 ? s_empty : m_path_components[0];
    }

    bool operator==(const Path& that) const
    {
        return m_type == that.m_type && m_path_components == that.m_path_components;
    }

protected:
    inline static const std::string s_empty{};

private:
    Type m_type;

    std::vector<std::string> m_path_components;
};

/** Representation of an optional query component preceded by a question mark (?)
 * A sequence of (url encoded) strings separated by a delimiter (&)
 */
class Query : public Component
{
public:
    Query() : Component()
    {
    }

    Query(const std::string& s) : Component(s)
    {
        if (s.length())
        {
            std::string::size_type pos1 = 0;
            while (pos1 != std::string::npos)
            {
                std::string::size_type pos2 = s.find(m_delimiter, pos1);

                if (pos2 == std::string::npos)
                {
                    m_query_components.push_back(somi::url::Decode(s.substr(pos1)));
                    pos1 = std::string::npos;
                }
                else
                {
                    m_query_components.push_back(somi::url::Decode(s.substr(pos1, pos2 - pos1)));
                    pos1 = pos2 + 1;
                    if (pos1 >= s.length())
                        pos1 = std::string::npos;
                }
            }
        }
    }

    std::string toString() const override
    {
        std::string s;

        for (const auto& comp : m_query_components)
        {
            if (s.length())
                s += m_delimiter;
            s += somi::url::Encode(comp);
        }
        return s;
    }

    bool defined() const override
    {
        return m_query_components.size() != 0;
    }

    /**
     * Access to the list of query sub-components
     * by default we split query to components using character '&'
     */
    const std::vector<std::string>& components() const
    {
        return m_query_components;
    }

protected:
private:
    /// The character which delimiting query components
    static constexpr char m_delimiter = '&';

    /// storage for parsed components
    std::vector<std::string> m_query_components;
};

class Address : public Component
{
public:
    Address() : Component()
    {
    }

    Address(std::string_view s) : Component(s)
    {
        std::string s_scheme, s_userinfo, s_host, s_port, s_path, s_query;

        parse(s, s_scheme, s_userinfo, s_host, s_port, s_path, s_query);

        m_scheme = Scheme(s_scheme);
        m_host = Host(somi::url::Decode(s_host));
        m_port = Port(s_port);
        m_path = Path(s_path);
        m_query = Query(s_query);
    }

    template<typename S, typename H, typename PO, typename PA>
        requires std::constructible_from<Scheme, S> && std::constructible_from<Host, H> && std::constructible_from<Port, PO>
                     && std::constructible_from<Path, PA>
    Address(S&& scheme, H&& host, PO&& port, PA&& path)
    : Component()
    , m_scheme(std::forward<S>(scheme))
    , m_host(std::forward<H>(host))
    , m_port(std::forward<PO>(port))
    , m_path(std::forward<PA>(path))
    {
    }

    std::string toString() const override
    {
        if (m_scheme.typeof() == Scheme::Type::unknown)
            return "";

        std::string strPort;

        if (m_port.typeof() == Port::Type::unknown)
        {
            int iPort = tcp_port();
            if (iPort >= 0)
                strPort = std::to_string(iPort);
        }
        else
            strPort = m_port.toString();

        std::string res = m_scheme.toString() + ":";

        if (m_host.typeof() != Host::Type::unknown)
        {
            res += "//" + (m_scheme.typeof() == Scheme::Type::unix ? somi::url::Encode(m_host.toString()) : m_host.toString())
                + (strPort.empty() ? "" : ":" + strPort);
        }

        if (m_path.size())
            res += m_path.toString();

        if (query().defined())
        {
            res += "?" + query().toString();
        }

        return res;
    }

    const Scheme& scheme() const
    {
        return m_scheme;
    }

    void scheme(Scheme value)
    {
        m_scheme = value;

        m_component = toString();
    }

    const Host& host() const
    {
        return m_host;
    }

    Address& host(Host value)
    {
        m_host = value;
        m_component = toString();
        return *this;
    }

    Address& host(std::string_view value)
    {
        return host(Host(value));
    }

    const Port& port() const
    {
        return m_port;
    }

    Port& port(Port value)
    {
        m_port = value;
        m_component = toString();
        return m_port;
    }

    int tcp_port() const
    {
        if (m_port.defined())
            return m_port.tcp_port();

        switch (m_scheme.typeof())
        {
            case Scheme::Type::https:
                return 443;
            case Scheme::Type::gcs:
                return 443;
            case Scheme::Type::gch:
                return 443;
            case Scheme::Type::s3:
                return 443;
            case Scheme::Type::http:
                return 80;
            default:
                break;
        }
        return -1;
    }

    const Path& path() const
    {
        return m_path;
    }

    Path& path(Path value)
    {
        m_path = value;
        m_component = toString();
        return m_path;
    }

    const Query& query() const
    {
        return m_query;
    }

    // специфика DICOM, первый компонент пути мы назваем AE Title
    const std::string& aetitle() const
    {
        return m_path.aetitle();
    }

    void aetitle(const std::string& value)
    {
        if (value.size() == 0 || value[0] != '/')
        {
            m_path = Path("/" + value);
        }
        else
            m_path = Path(value);
    }

    bool isSecure() const
    {
        return m_scheme.isSecure();
    }

    bool defined() const override
    {
        switch (m_scheme.typeof())
        {
            case Scheme::Type::unix:
                return m_host.defined();
            case Scheme::Type::file:
            case Scheme::Type::aws_s3:
                return m_path.defined();
            case Scheme::Type::s3:
                return m_host.defined() && m_path.defined();
            case Scheme::Type::config:
                return m_path.defined();
            case Scheme::Type::http:
            case Scheme::Type::https:
                return m_host.defined();
            default:
                return m_scheme.defined() && m_host.defined() && m_port.defined();
        }
    }

    virtual bool matches(const Address& address) const
    {
        switch (m_scheme.typeof())
        {
            case Scheme::Type::file:
            case Scheme::Type::aws_s3:
            case Scheme::Type::config:
                return m_scheme.matches(address.scheme()) && m_path.matches(address.path());
            case Scheme::Type::s3:
                return m_scheme.matches(address.scheme()) && m_host.matches(address.host()) && m_path.matches(address.path())
                    && (m_port.defined() || address.port().defined() ? m_port.matches(address.port()) : true);
            default:
                return m_scheme.matches(address.scheme()) && m_host.matches(address.host()) && m_port.matches(address.port())
                    && m_path.matches(address.path());
        }
    }

    bool operator==(const Address& rhs) const
    {
        return m_scheme == rhs.m_scheme && m_host == rhs.m_host && m_port == rhs.m_port && m_path == rhs.m_path;
    }

    friend std::size_t hash_value(const Address& k) noexcept
    {
        std::size_t h = std::hash<std::string>{}(k.toString());
        return h;
    }

    /** splits URL string into components
     * recognized patterns are:
     *  {schema}://{userinfo}@{[ipv6 or cidr] | ipv4 | host name}:{tcp port number}/{path}?{query}
     */
    static void parse(std::string_view s,
        std::string& scheme,
        std::string& userinfo,
        std::string& host,
        std::string& port,
        std::string& path,
        std::string& query)
    {
        // regexp is too slow for this simple work
        std::string_view::size_type pos1 = 0;

        // scheme
        std::string_view::size_type pos2 = s.find(":", pos1);
        if (pos2 == std::string_view::npos)
            pos2 = s.length();
        scheme = s.substr(pos1, pos2 - pos1);
        pos1 = pos2 + 1;
        if (pos1 >= s.length())
            return;

        if (s.substr(pos1, 2) == "//")
        {
            pos1 += 2;
            // authority, count [ and ] to skip internal /
            int br = 0;
            bool auth_end = false;
            for (pos2 = pos1; !auth_end && (pos2 < s.length());)
            {
                switch (s[pos2])
                {
                    case '[':
                        br++;
                        pos2++;
                        break;
                    case ']':
                        br--;
                        pos2++;
                        break;
                    case '/':
                        if (!br)
                        {
                            auth_end = true;
                        }
                        else
                            pos2++;
                        break;
                    default:
                        pos2++;
                        break;
                }
            }
            if (!auth_end)
                pos2 = s.length();

            std::string_view authority = s.substr(pos1, pos2 - pos1), hostport;
            std::string_view::size_type pos3 = s.find('@');
            if (pos3 != std::string_view::npos)
            {
                userinfo = authority.substr(0, pos3);
                hostport = authority.substr(pos3 + 1);
            }
            else
            {
                hostport = authority;
            }
            if (hostport.length())
            {
                // пытаемся найти последний символ ':', который не является частью ipv6 адреса
                std::string_view::size_type pos4 = hostport.find_last_of(":]");
                if (pos4 == std::string_view::npos || hostport[pos4] == ']')
                {
                    // есть только имя хоста
                    host = hostport;
                }
                else
                {
                    // есть и имя хоста и порт
                    host = hostport.substr(0, pos4);
                    port = hostport.substr(pos4 + 1);
                }
            }
            pos1 = pos2;
        }
        else
        {
            if (s[pos1] != '/')
                return;
        }

        if (pos1 >= s.length())
            return;

        // path
        pos2 = s.find_first_of("?#", pos1);
        if (pos2 == std::string_view::npos)
            pos2 = s.length();
        path = s.substr(pos1, pos2 - pos1);

        pos1 = pos2;
        if (pos1 >= s.length())
            return;

        if (s[pos1] == '?')
        {
            pos1++;
            if (pos1 >= s.length())
                return;

            // query
            pos2 = s.find_first_of("#", pos1);
            if (pos2 == std::string_view::npos)
                pos2 = s.length();
            query = s.substr(pos1, pos2 - pos1);
        }
        // fragment
    }

protected:
    Scheme m_scheme;
    Host m_host;
    Port m_port;
    Path m_path;
    Query m_query;

private:
};

class UnixDomainAddress : public Address
{
public:
    UnixDomainAddress(std::string_view path) : Address(Scheme::Type::unix, path, Port(), Path())
    {
    }
};

class Addresses
{
public:
    Addresses()
    {
    }

    Addresses(std::vector<Address> addresses) : m_addresses(addresses)
    {
    }

    Addresses(const Addresses& addresses) : m_addresses(addresses.m_addresses)
    {
    }

    Addresses(Addresses&& addresses) noexcept : m_addresses(std::move(addresses.m_addresses))
    {
    }

    Addresses(std::vector<Address>&& addresses) noexcept : m_addresses(std::move(addresses))
    {
    }

    Addresses(const std::string& s)
    {
        parse(s);
    }

    void parse(const std::string& s)
    {
        m_addresses.clear();

        std::string::size_type pos1 = 0;

        while (pos1 < s.length())
        {
            std::string::size_type pos2 = s.find(',', pos1);

            if (pos2 == std::string::npos)
            {
                std::string sa = s.substr(pos1);

                m_addresses.emplace_back(sa);

                break;
            }
            else
            {
                std::string sa = s.substr(pos1, pos2 - pos1);

                m_addresses.emplace_back(sa);
            }

            pos1 = pos2 + 1;
        }
    }

    size_t size() const
    {
        return m_addresses.size();
    }

    Address address(unsigned int pos) const
    {
        Address a;

        if (pos < m_addresses.size())
            a = m_addresses[pos];

        return a;
    }

    void push_back(Address address)
    {
        m_addresses.push_back(address);
    }

    const std::vector<Address>& addresses() const
    {
        return m_addresses;
    }

    std::vector<Address>& addresses()
    {
        return m_addresses;
    }

    std::string toString() const
    {
        std::string s;

        for (const auto& a : m_addresses)
        {
            std::string st = a.toString();

            if (st.length())
            {
                if (s.length())
                    s += ",";
                s += st;
            }
        }
        return s;
    }

    bool matches_any(const Address& address) const
    {
        if (std::any_of(m_addresses.cbegin(),
                m_addresses.cend(),
                [&address](const auto& a) -> bool
                {
                    return a.matches(address);
                }))
        {
            return true;
        }
        return false;
    }


protected:
    std::vector<Address> m_addresses;
};

// RFC 2397 data: protocol
class DataAddress : public Component
{
public:
    DataAddress() : Component()
    {
    }

    DataAddress(const std::string& s) : Component(s)
    {
        std::vector<std::string> s_parameters;
        std::string s_data;

        parse(s, s_parameters, s_data);

        m_parameters = s_parameters;
        m_data = s_data;
    }

    DataAddress(std::vector<std::string> parameters, std::string data) : Component(), m_parameters(parameters), m_data(data)
    {
    }

    std::string toString() const override
    {
        std::string s = "data:";

        for (std::vector<std::string>::size_type i = 0; i < m_parameters.size(); i++)
        {
            if (i > 0)
                s += ";";
            s += m_parameters[i];
        }

        s += "," + m_data;

        return s;
    }

    /// returns data parameters as described in rfc2397
    const std::vector<std::string>& parameters() const
    {
        return m_parameters;
    }

    /// returns data as it was captured from url without decoding
    const std::string& data() const
    {
        return m_data;
    }

    /// returns data media-type if it available
    std::string mediaType() const
    {
        if (m_parameters.size() == 0)
            return "";

        return m_parameters[0];
    }

    /// returns data encoding type if it available
    std::string encoding() const
    {
        if (m_parameters.size() < 2)
            return "";

        return m_parameters.back();
    }

    /** splits URL string into components
     * recognized patterns are:
     *  data:[<mediatype>][;base64],<data>
     */
    static void parse(const std::string& s, std::vector<std::string>& parameters, std::string& data)
    {
        std::string::size_type pos1 = 0;

        // scheme
        if (s.substr(pos1, 5) != "data:")
            return;

        pos1 = pos1 + 5;
        if (pos1 >= s.length())
            return;

        // parameters
        std::string::size_type pos2 = s.find(',', pos1);
        if (pos2 == std::string::npos)
            pos2 = s.length();

        std::string params = s.substr(pos1, pos2 - pos1);

        if (params.length())
        {
            std::string::size_type pos1_ = 0;
            while (pos1_ != std::string::npos)
            {
                std::string::size_type pos2_ = params.find(';', pos1_);

                if (pos2_ == std::string::npos)
                {
                    parameters.push_back(params.substr(pos1_));
                    pos1_ = std::string::npos;
                }
                else
                {
                    parameters.push_back(params.substr(pos1_, pos2_ - pos1_));
                    pos1_ = pos2_ + 1;
                    if (pos1_ >= params.length())
                        pos1_ = std::string::npos;
                }
            }
        }

        pos1 = pos2 + 1;
        if (pos1 >= s.length())
            return;

        data = s.substr(pos1);
    }

protected:
    std::vector<std::string> m_parameters;
    std::string m_data;

private:
};

/** Interface for address resolving (config: -> real address) helper
 */

class AddressResolver
{
public:
    virtual Addresses resolve(const Address& address) const = 0;
    virtual Addresses resolve(const std::vector<Address>& addresses) const
    {
        Addresses results;

        for (const auto& a : addresses)
        {
            Addresses list = resolve(a);
            for (auto& a2 : list.addresses())
            {
                results.addresses().push_back(std::move(a2));
            }
        }
        return results;
    }

    virtual ~AddressResolver()
    {
    }
};

std::string to_string(const std::vector<Address>& addresses);

}
}

namespace std
{
template<>
struct hash<somi::net::Address>
{
    std::size_t operator()(const somi::net::Address& k) const noexcept
    {
        std::size_t h = std::hash<std::string>{}(k.toString());
        return h;
    }
};
}
#endif
