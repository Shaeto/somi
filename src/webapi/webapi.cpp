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
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <somi/auth/access.h>
#include <somi/webapi/webstream.h>
#include <regex>
#include <algorithm>
#include <cctype>
#include <exception>
#include <functional>
#include <istream>
#include <iterator>
#include <list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#ifndef _MSC_VER
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#endif
#ifdef HAVE_FCNTL_H
#include <fcntl.h> /* needed on Solaris for O_RDONLY */
#endif

#include <somi/utils/sysutils.h>
#include <somi/utils/strutil.h>
#include <json/reader.h>
#include <json/writer.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webutils.h>
#include <cstring>
#include <vector>
#include <unordered_map>
#include <memory>

#include "CivetServer.h"
#include "civetweb.h"
#include "json/value.h"

struct mg_connection;

namespace somi
{

namespace web
{

// aux
static const char* _mg_strcasestr(const char* big_str, const char* small_str)
{
    int i;
    size_t big_len = strlen(big_str);
    size_t small_len = strlen(small_str);
    for (i = 0; i <= (static_cast<int>(big_len) - static_cast<int>(small_len)); i++)
    {
        if (mg_strncasecmp(big_str + i, small_str, small_len) == 0)
        {
            return big_str + i;
        }
    }
    return nullptr;
}

static int _get_request_len(const char* buf, size_t buflen)
{
    const char *s, *e;
    int len = 0;

    for (s = buf, e = s + buflen - 1; len <= 0 && s < e; s++)
    {
        if (!isprint(*reinterpret_cast<const unsigned char*>(s)) && *s != '\r' && *s != '\n'
            && *reinterpret_cast<const unsigned char*>(s) < 128)
        {
            len = -1;
            break;
        }
        else if (s[0] == '\n' && s[1] == '\n')
        {
            len = static_cast<int>(s - buf) + 2;
        }
        else if (s[0] == '\n' && &s[1] < e && s[1] == '\r' && s[2] == '\n')
        {
            len = static_cast<int>(s - buf) + 3;
        }
    }
    return len;
}

using namespace std::literals;

somi::access::Scope SomiDemoScope(somi::access::SCOPE_DEMO);

std::string_view to_string_view(HTTPRequestMethod method)
{
    switch (method)
    {
        case HTTPRequestMethod::kGET:
            return "GET"sv;
        case HTTPRequestMethod::kPOST:
            return "POST"sv;
        case HTTPRequestMethod::kPUT:
            return "PUT"sv;
        case HTTPRequestMethod::kPATCH:
            return "PATCH"sv;
        case HTTPRequestMethod::kHEAD:
            return "HEAD"sv;
        case HTTPRequestMethod::kDELETE:
            return "DELETE"sv;
        case HTTPRequestMethod::kOPTIONS:
            return "OPTIONS"sv;
        default:
            break;
    }
    return "UNKNOWN"sv;
}

std::string to_string(HTTPRequestMethod method)
{
    return std::string(to_string_view(method));
}

RoutePath::RoutePath(
    std::string uri, std::vector<HTTPRequestMethod> methods, std::unordered_map<std::string, std::string> params, int path_id)
: m_path_id(path_id)
{
    somi::strutil::Tokenizer tknz(uri, "/"sv);

    size_t pph_num = 0;

    // extract all placeholder from the route path
    while (tknz.nextToken(false))
    {
        // path placeholder
        std::string word, pph, pph_value;
        word = tknz.getToken();

        // skip first placeholder it must be empty
        if (!pph_num++)
            continue;

        if (word.length())
        {
            switch (word[0])
            {
                case ':':
                {
                    pph = word.substr(1, std::string::npos);
                    auto it = params.find(pph);
                    if (it != params.end())
                    {
                        pph_value = it->second;
                    }
                    else
                        pph_value = "[^\\/.]+";

                    m_path_params.emplace_back(pph);
                }
                break;
                case '#':
                {
                    pph = word.substr(1, std::string::npos);
                    auto it = params.find(pph);
                    if (it != params.end())
                    {
                        pph_value = it->second;
                    }
                    else
                        pph_value = "[^\\/]+";

                    m_path_params.emplace_back(pph);
                }
                break;
                case '*':
                {
                    pph = word.substr(1, std::string::npos);
                    auto it = params.find(pph);
                    if (it != params.end())
                    {
                        pph_value = it->second;
                    }
                    else
                        pph_value = ".+";

                    m_path_params.emplace_back(pph);
                }
                break;
                default:
                    pph = word;
            }
        }
        m_placeholders.emplace_back(pph, pph_value);
    }
    m_methods = methods;
    compile();
}

bool RoutePath::match(const HTTPRequest& req, std::unordered_map<std::string, std::string>& results) const
{
    std::smatch pieces_match;

    if (!std::any_of(m_methods.cbegin(),
            m_methods.cend(),
            [&req](const auto& m)
            {
                return m == HTTPRequestMethod::kANY || m == req.method();
            }))
        return false;

    if (!std::regex_match(req.uri(), pieces_match, m_regexp))
        return false;

    for (size_t i = 1; i < pieces_match.size(); ++i)
    {
        std::ssub_match sub_match = pieces_match[i];
        std::string piece = sub_match.str();

        if (m_path_params.size() >= i)
        {
            results.emplace(m_path_params[i - 1], piece);
        }
    }
    return true;
}

void RoutePath::compile()
{
    std::string route_pattern = "^";

    // combine all path placeholder into the regular expression
    for (const auto& v : m_placeholders)
    {
        if (v.second.length())
        {
            route_pattern += "/(" + v.second + ")";
        }
        else
        {
            route_pattern += "/" + v.first;
        }
    }
    route_pattern += "$";

    // get regex flags
    std::regex::flag_type refl = std::regex::ECMAScript | std::regex::optimize;
    // refl |= std::regex::icase;
    // = std::regex_constants::match_default | std::regex_constants::format_sed;

    m_regexp = std::regex(route_pattern, refl);
}

std::vector<std::unordered_map<std::string, std::string>> HTTPRequest::accepts(
    const std::string& content_type, const std::vector<std::pair<std::string, std::string>>& content_options) const
{
    std::vector<std::unordered_map<std::string, std::string>> r;

    auto content_ = somi::strutil::split(content_type, "/"sv);
    if (content_.size() != 2)
        // content type must be specified as <MIME_type>/<MIME_subtype>
        return r;

    for (const auto& it : accept())
    {
        auto mime = somi::strutil::split(it.first, "/"sv);

        if (mime.size() != 2)
            continue;

        // match the document mime type
        if ((mime[0] != "*" && content_[0] != "*" && mime[0] != content_[0])
            || (mime[1] != "*" && content_[1] != "*" && mime[1] != content_[1]))
            continue;

        // match the document mime options if provided
        bool opts_matched = true;
        for (const auto& o : content_options)
        {
            auto it2 = it.second.find(o.first);
            if (it2 == it.second.end())
            {
                opts_matched = false;
                break;
            }
            if (o.first == "type"sv)
            {
                auto req_subtype_parts = somi::strutil::split(o.second, "/"sv);
                auto cli_subtype_parts = somi::strutil::split(it2->second, "/"sv);
                if (req_subtype_parts.size() != 2 || cli_subtype_parts.size() != 2)
                {
                    if (o.second != it2->second)
                    {
                        opts_matched = false;
                        break;
                    }
                }
                else
                {
                    if ((req_subtype_parts[0] != "*" && cli_subtype_parts[0] != "*"
                            && req_subtype_parts[0] != cli_subtype_parts[0])
                        || (req_subtype_parts[1] != "*" && cli_subtype_parts[1] != "*"
                            && req_subtype_parts[1] != cli_subtype_parts[1]))
                    {
                        opts_matched = false;
                        break;
                    }
                }
            }
            else
            {
                if (o.second != it2->second)
                {
                    opts_matched = false;
                    break;
                }
            }
        }
        if (opts_matched)
        {
            r.push_back(it.second);
        }
    }

    return r;
}

bool HTTPRequest::accept(
    const std::string& content_type, const std::vector<std::pair<std::string, std::string>>& content_options) const
{
    auto content_ = somi::strutil::split(content_type, "/"sv);
    if (content_.size() != 2)
        // content type must be specified as <MIME_type>/<MIME_subtype>
        return false;

    for (const auto& it : accept())
    {
        auto mime = somi::strutil::split(it.first, "/"sv);

        if (mime.size() != 2)
            continue;

        // match the document mime type
        if ((mime[0] != "*" && content_[0] != "*" && mime[0] != content_[0])
            || (mime[1] != "*" && content_[1] != "*" && mime[1] != content_[1]))
            continue;

        // match the document mime options if provided
        bool opts_matched = true;
        for (const auto& o : content_options)
        {
            auto it2 = it.second.find(o.first);
            if (it2 == it.second.end())
            {
                opts_matched = false;
                break;
            }
            if (o.first == "type"sv)
            {
                auto req_subtype_parts = somi::strutil::split(o.second, "/"sv);
                auto cli_subtype_parts = somi::strutil::split(it2->second, "/"sv);
                if (req_subtype_parts.size() != 2 || cli_subtype_parts.size() != 2)
                {
                    if (o.second != it2->second)
                    {
                        opts_matched = false;
                        break;
                    }
                }
                else
                {
                    if ((req_subtype_parts[0] != "*" && cli_subtype_parts[0] != "*"
                            && req_subtype_parts[0] != cli_subtype_parts[0])
                        || (req_subtype_parts[1] != "*" && cli_subtype_parts[1] != "*"
                            && req_subtype_parts[1] != cli_subtype_parts[1]))
                    {
                        opts_matched = false;
                        break;
                    }
                }
            }
            else
            {
                if (o.second != it2->second)
                {
                    opts_matched = false;
                    break;
                }
            }
        }
        if (opts_matched)
            return true;
    }

    return false;
}

std::string HTTPRequest::info() const
{
    std::string msg;

    msg.reserve(512);

    msg = "[" + remote_addr() + "]";

    msg += " ";
    msg += somi::web::to_string_view(method());

    msg += " [" + uri() + "]";

    const auto& params = param();

    for (const auto& [key, values] : params)
    {
        if (msg.length())
            msg += " "sv;

        msg += key;
        msg += "=["sv;
        for (size_t i = 0; i < values.size(); i++)
        {
            if (i)
                msg += ",";
            msg += values[i];
        }
        msg += "]"sv;
    }

    auto len = content_length();
    if (len)
    {
        msg += " CONTENT_LENGTH=" + std::to_string(len);
    }

    return msg;
}

void HTTPRequestHandler::audit(const somi::access::Credential& credential,
    const HTTPRequest& req,
    const std::string& subject,
    const Json::Value& from,
    const Json::Value& to) const
{
    std::string msg;

    msg.reserve(512);

    msg = "CLIENT ["sv;
    msg += credential.get_auth_id() + "/" + credential.get_auth_role() + "/" + credential.get_auth_name() + "]";

    msg += " FROM [" + req.remote_addr() + "]";

    switch (req.method())
    {
        case HTTPRequestMethod::kGET:
            msg += " GOT"sv;
            break;
        case HTTPRequestMethod::kPOST:
            msg += " CREATED"sv;
            break;
        case HTTPRequestMethod::kPUT:
            msg += " CHANGED"sv;
            break;
        case HTTPRequestMethod::kPATCH:
            msg += " CHANGED"sv;
            break;
        case HTTPRequestMethod::kHEAD:
            msg += " HEAD"sv;
            break;
        case HTTPRequestMethod::kDELETE:
            msg += " DELETED"sv;
            break;
        case HTTPRequestMethod::kOPTIONS:
            msg += " OPTIONS"sv;
            break;
        default:
            msg += " ???"sv;
    }

    msg += " "sv;
    msg += subject;

    if (from.type() != Json::nullValue)
    {
        msg += "\nORIGINAL DATA: "sv;

        try
        {
            Json::StreamWriterBuilder builder;
            builder["emitUTF8"] = true;
            builder["indentation"] = "";
            builder["wrapLineAfterLength"] = 80;
            msg += Json::writeString(builder, from);
        }
        catch (const std::exception& e)
        {
        }
    }

    if (to.type() != Json::nullValue)
    {
        msg += "\nNEW DATA: "sv;

        try
        {
            Json::StreamWriterBuilder builder;
            builder["emitUTF8"] = true;
            builder["indentation"] = "";
            builder["wrapLineAfterLength"] = 80;
            msg += Json::writeString(builder, to);
        }
        catch (const std::exception& e)
        {
        }
    }

    audit(msg);
}

bool HTTPRequestHandler::hasAccess(const somi::access::Credential& credential,
    [[maybe_unused]] const HTTPRequest& req,
    somi::access::Permission permission) const
{
    if (scopes().allowsAny())
        return true;

    if (!credential.valid())
        return false;

    return std::any_of(scopes().list().cbegin(),
        scopes().list().cend(),
        [&credential, &permission](const auto& s)
        {
            return credential.hasAccess(s, permission);
        });
}

//
class HTTPRequestCivetWeb final : public HTTPRequest
{
    friend class HTTPServer;

public:
    HTTPRequestCivetWeb(HTTPRequestMethod method, CivetServer* server, mg_connection* conn)
    : m_method(method)
    , m_SSL(false)
    , m_server(server)
    , m_conn(conn)
    {
        if (!m_server || !m_conn)
            throw CivetException("Invalid parameter");

        m_path_id = 0;

        const struct mg_request_info* req_info = mg_get_request_info(m_conn);

        // get request URI and parse REST styled parameters
        if (req_info)
        {
            if (req_info->request_uri)
            {
                m_uri = req_info->request_uri;
            }

            m_SSL = (req_info->is_ssl == 1);

            if (req_info->remote_user)
                m_remote_user = req_info->remote_user;
        }

        std::string s;

        if (HTTPRequestCivetWeb::header("X-Forwarded-Host", s))
        {
            auto _x_values = somi::strutil::split(s, ",");
            if (!_x_values.empty())
            {
                const std::string& _first_value = _x_values.front();
                std::string _x_value = somi::strutil::trim(_first_value);
                if (!_x_value.empty())
                    m_host = _first_value;
            }
        }

        if (HTTPRequestCivetWeb::header("X-Forwarded-For", s))
        {
            auto _x_values = somi::strutil::split(s, ",");
            if (!_x_values.empty())
            {
                const std::string& _first_value = _x_values.front();
                std::string _x_value = somi::strutil::trim(_first_value);
                if (!_x_value.empty())
                    m_remote_addr = _first_value;
            }
        }

        if (HTTPRequestCivetWeb::header("X-Forwarded-Proto", s))
        {
            auto _x_values = somi::strutil::split(s, ",");
            if (!_x_values.empty())
            {
                const std::string& _first_value = _x_values.front();
                std::string _x_value = somi::strutil::trim(_first_value);
                if (!_x_value.empty())
                {
                    if (!mg_strncasecmp(_first_value.c_str(), "https", 5))
                    {
                        m_SSL = true;
                    }
                }
            }
        }

        m_protocol = m_SSL ? "https" : "http";

        if (fetch_form() < 0)
            fetch_all_query_params();

        fetch_all_accepts(true, true);
    }

    ssize_t content_length() const override
    {
        ssize_t ret = -1;
        const struct mg_request_info* req_info = mg_get_request_info(m_conn);

        if (req_info)
        {
            ret = req_info->content_length;
        }
        return ret;
    }

    size_t content(std::string& sContent, [[maybe_unused]] size_t nMaxLen) const override
    {
        sContent = CivetServer::getPostData(m_conn);
        return sContent.size();
    }

    std::unique_ptr<InputStream> begin_transfer() const override
    {
        class SomiWebCivetInputStream : public InputStream
        {
        public:
            SomiWebCivetInputStream(struct mg_connection* conn) : m_conn(conn), m_pos(0){};

            ssize_t rtellp() const override
            {
                return static_cast<ssize_t>(m_pos);
            }

            ssize_t read(uint8_t* s, size_t count) override
            {
                if (!m_conn)
                    return -1;

                return static_cast<ssize_t>(mg_read(m_conn, s, count));
            }

        protected:
        private:
            struct mg_connection* m_conn;
            size_t m_pos;
        };

        HTTPRequestMethod m = method();

        if ((m == HTTPRequestMethod::kPOST || m == HTTPRequestMethod::kPUT) && content_length() < 0)
        {
            std::string encoding;
            if (!header("Transfer-Encoding", encoding) || encoding != "chunked")
            {
                throw std::invalid_argument("Client must use chunked transfer encoding if content length is undefined");
            }
        }

        std::string expect;
        if (header("Expect", expect))
        {
            if (expect != "100-continue")
            {
                mg_send_http_error(m_conn, 417, "Error: Can not fulfill expectation");
                throw std::invalid_argument("Can not fulfill expectation");
            }
            mg_printf(m_conn, "HTTP/1.1 100 Continue\r\n\r\n");
        }

        return std::make_unique<SomiWebCivetInputStream>(m_conn);
    }

    std::unique_ptr<DocumentInputStream> begin_document_transfer(
        std::string& container_type, std::string& content_type) const override
    {
        std::string ct;

        if (!header("content-type", ct))
        {
            ct = "application/octet-stream";
        }

        // decode content type string
        auto ct_opts = somi::web::parse_header_value(ct);
        std::string ct_main;
        auto it = ct_opts.find("");
        if (it != ct_opts.end())
        {
            ct_main = it->second;
            somi::web::lcase(ct_main);
        }

        container_type = ct;
        content_type = ct_main;

        if (ct_main == "multipart/related")
        {
            it = ct_opts.find("boundary");
            if (it == ct_opts.end() || it->second.length() == 0)
            {
                throw std::invalid_argument("Empty boundary in multipart/related document header");
            }
            std::string boundary = it->second;

            auto strm = begin_transfer();
            return std::make_unique<MultipartRelatedDocumentInputStream>(std::move(strm), boundary);
        }
        else
        {
            std::string content_name;
            header("content-id", content_name);

            auto strm = begin_transfer();
            return std::make_unique<SimpleDocumentInputStream>(std::move(strm), content_name, ct, content_length());
        }
    }

#ifndef MG_BUF_LEN
#define MG_BUF_LEN (8192)
#endif

    // based on deprecated mg_upload

    size_t content(std::vector<multipart_content_t>& vContent,
        std::string& sReport,
        const std::function<std::string()>& fGetFileName) const override
    {
        const char *content_type_header, *boundary_start;
        char buf[8192], type[128], boundary[128];
        size_t i, num_uploaded_files = 0;
        size_t bl, boundary_len, len = 0;

        // Extract boundary string from the Content-Type header
        if ((content_type_header = mg_get_header(m_conn, "Content-Type")) == nullptr
            || (boundary_start = _mg_strcasestr(content_type_header, "boundary=")) == nullptr
            || (sscanf(boundary_start, "boundary=\"%127[^\"]\"", boundary) == 0
                && sscanf(boundary_start, "boundary=%127s", boundary) == 0)
            || boundary[0] == '\0')
        {
            sReport = "Wrong header";
            return num_uploaded_files;
        }

        boundary_len = strlen(boundary);
        bl = boundary_len + 4;  // \r\n--<boundary>
        for (;;)
        {
            int n, headers_len_, eof;
            multipart_content_t info_;

            // Pull in headers
            while ((n = mg_read(m_conn, buf + len, sizeof(buf) - len)) > 0)
            {
                len += static_cast<size_t>(n);
            }

            if (n < 0)
            {
                sReport = "Error reading data";
                break;
            }

            if ((headers_len_ = _get_request_len(buf, len)) <= 0)
            {
                sReport += "Wrong header length, content type or boundary is missing";
                break;
            }
            size_t headers_len = static_cast<size_t>(headers_len_);

            // Fetch content type
            type[0] = '\0';
            for (i = 0; i < headers_len; i++)
            {
                if (buf[i] == '\r' && buf[i + 1] == '\n')
                {
                    buf[i] = buf[i + 1] = '\0';
                    size_t j = i + 2;
                    sscanf(&buf[j], "Content-Type: %127s", type);
                }
            }

            // check 1st line
            if (type[0] == '\0')
            {
                sscanf(&buf[1], "Content-Type: %127s", type);
            }

            // Move data to the beginning of the buffer
            memmove(buf, &buf[headers_len], len - headers_len);
            len -= headers_len;
            FILE* fp = nullptr;
            info_.path = fGetFileName();
            info_.size = 0;
            info_.type = strlen(type) == 0 ? "application/octet-stream" : type;  // set default
            info_.data = nullptr;

            // Open file in binary mode
            if ((fp = fopen(info_.path.c_str(), "wb")) == nullptr)
            {
                sReport += "Wrong file path : ";
                sReport += info_.path;
            }

            // Read POST data, write into file until boundary is found
            eof = n = 0;
            do
            {
                len += static_cast<size_t>(n);
                for (i = 0; i < len - bl; i++)
                {
                    if (!memcmp(&buf[i], "\r\n--", 4))
                    //&& memcmp(&buf[i + 4], boundary, boundary_len))
                    {
                        // Found boundary, that's the end of file data.
                        // TODO: add fwrite result. If fwrite(...) != i then error
                        fwrite(buf, 1, i, fp);
                        info_.size += i;
                        eof = 1;
                        memmove(buf, &buf[i + bl], len - (i + bl));
                        len -= i + bl;
                        break;
                    }
                }
                if (!eof && len > bl)
                {
                    // TODO: add fwrite result. If fwrite(...) != (len - bl) then error
                    fwrite(buf, 1, len - bl, fp);
                    info_.size += (len - bl);
                    memmove(buf, &buf[len - bl], bl);
                    len = bl;
                }
            } while (!eof && (n = mg_read(m_conn, buf + len, sizeof(buf) - len)) > 0);
            fclose(fp);

            if (eof)
            {
                vContent.push_back(info_);
                num_uploaded_files++;
            }
            else
            {
                // DEBUG
                vContent.push_back(info_);
                num_uploaded_files++;

                sReport += "Wrong state";
            }
        }

        return num_uploaded_files;
    }

    bool isSSL() const override
    {
        return m_SSL;
    }

    bool header(const std::string& name, std::string& value, [[maybe_unused]] size_t occurrence = 0) const override final
    {
        // TBD add "occurrence" handling
        const char* val = CivetServer::getHeader(m_conn, name);
        if (val == nullptr)
            return false;

        value = val;
        return true;
    }

    bool param(const std::string& name, std::string& value) const override
    {
        auto it = m_parameters.find(name);
        if (it != m_parameters.end())
        {
            if (it->second.size() == 0)
                return false;
            value = it->second[0];
            return true;
        }
        return false;
    }

    bool param(const std::string& name, std::vector<std::string>& value) const override
    {
        auto it = m_parameters.find(name);
        if (it != m_parameters.end())
        {
            value = it->second;
            return true;
        }
        return false;
    }

    const std::unordered_map<std::string, std::vector<std::string>>& param() const override
    {
        return m_parameters;
    }

    bool cookie(const std::string& name, std::string& value) const override
    {
        try
        {
            return CivetServer::getCookie(m_conn, name, value);
        }
        catch (const std::exception& e)
        {
        }
        return false;
    }

    const std::vector<std::pair<std::string, std::unordered_map<std::string, std::string>>>& accept() const override
    {
        return m_accepts;
    }


    Json::Value json() const override
    {
        std::string body;

        char buf[2048];
        int r = mg_read(m_conn, buf, sizeof(buf));
        while (r > 0)
        {
            body += std::string(buf, static_cast<size_t>(r));
            r = mg_read(m_conn, buf, sizeof(buf));
        }

        Json::Value json;

        Json::CharReaderBuilder rbuilder;
        rbuilder["collectComments"] = false;

        std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());

        try
        {
            std::string errorbuffer;

            if (!reader->parse(body.c_str(), body.c_str() + body.length(), &json, &errorbuffer))
                throw CivetException(std::string("Failed to parse message body as json: ") + errorbuffer);
        }
        catch (const std::exception& e)
        {
            throw;
        }
        return json;
    }

    int path_id() const override
    {
        return m_path_id;
    }

    HTTPRequestMethod method() const override
    {
        return m_method;
    }

    const std::string& protocol() const override
    {
        return m_protocol;
    }

    const std::string& host() const override
    {
        return m_host;
    }

    const std::string& uri() const override
    {
        return m_uri;
    }

    const std::string& remote_user() const override
    {
        return m_remote_user;
    }

    const std::string& remote_addr() const override
    {
        return m_remote_addr;
    }

    std::string info() const override
    {
        std::string msg = HTTPRequest::info();

        msg += " HEADERS [";

        const struct mg_request_info* req_info = mg_get_request_info(m_conn);
        if (req_info && req_info->num_headers > 0)
        {
            msg.reserve(msg.length() + static_cast<size_t>(req_info->num_headers) * 64);
            for (int i = 0; i < req_info->num_headers; i++)
            {
                const char* header_name = req_info->http_headers[i].name;
                const char* header_value = req_info->http_headers[i].value;

                if (header_name && header_value)
                {
                    msg += std::string(",") + header_name + "=" + header_value;
                }
            }
        }
        msg += "]";
        return msg;
    }

protected:
    // create request parameter
    // internal method
    void add_param(const std::string& name, std::string value) const
    {
        auto v = m_parameters.find(name);
        if (v == m_parameters.end())
        {
            m_parameters[name].push_back(std::move(value));
        }
        else
        {
            v->second.insert(v->second.begin(), std::move(value));
        }
    }

    // set the routing path identifier (optional)
    void path_id(int id) const
    {
        m_path_id = id;
    }

private:
    mutable int m_path_id;
    HTTPRequestMethod m_method;
    std::string m_protocol;
    std::string m_host;
    std::string m_uri;
    std::string m_remote_user;
    std::string m_remote_addr;
    bool m_SSL;

    CivetServer* m_server;
    mg_connection* m_conn;

    mutable std::unordered_map<std::string, std::vector<std::string>> m_parameters;

    std::vector<std::pair<std::string, std::unordered_map<std::string, std::string>>> m_accepts;

    void fetch_all_query_params() const
    {
        const struct mg_request_info* req_info = mg_get_request_info(m_conn);

        if (req_info && req_info->query_string)
        {
            m_parameters = somi::web::parse_query_string(req_info->query_string);
        }
    }

    int fetch_form()
    {
        // mg_form_data_handler fdh = {0};Allow only in C99, in C++ in will initialize first member (tm_sec)
        mg_form_data_handler fdh;
        std::memset(&fdh, 0, sizeof(fdh));

        fdh.user_data = this;

        fdh.field_found = []([[maybe_unused]] const char* key,
                              const char* filename,
                              char* path,
                              size_t pathlen,
                              [[maybe_unused]] void* user_data) -> int
        {
            // check if field is a file
            if (filename && *filename)
            {
                // TODO: register files in a class member
                std::string tempPath = filename;
                snprintf(path, pathlen, "%s", tempPath.c_str());

                return MG_FORM_FIELD_STORAGE_STORE;
            }
            // not a file
            return MG_FORM_FIELD_STORAGE_GET;
        };

        fdh.field_store =
            []([[maybe_unused]] const char* path, [[maybe_unused]] long long file_size, [[maybe_unused]] void* user_data) -> int
        {
            return 0;
        };

        fdh.field_get = [](const char* key, const char* value, size_t valuelen, void* user_data) -> int
        {
            if (key)
            {
                std::string name(key);

                static_cast<HTTPRequestCivetWeb*>(user_data)->m_parameters[name].emplace_back(value, valuelen);
            }
            // TODO: handle multiple calls for the same parameter
            // return MG_FORM_FIELD_STORAGE_GET;
            return MG_FORM_FIELD_HANDLE_NEXT;
        };

        return mg_handle_form_request(m_conn, &fdh);
    }

    // depends on fetch_all_params
    void fetch_all_accepts(bool allow_accept_param, bool accept_param_override_header)
    {
        std::string as, accept_;

        if (header("accept", as) && as.length())
            accept_ = as;

        if (allow_accept_param && param("accept", as) && as.length())
        {
            if (accept_param_override_header)
            {
                accept_ = as;
            }
            else
            {
                if (accept_.length())
                    accept_ += ",";
                accept_ += as;
            }
        }

        std::vector<std::string> re = somi::strutil::split(accept_, ","sv);

        for (const auto& s : re)
        {
            auto ac_opts = somi::web::parse_header_value(s);

            auto it = ac_opts.find("");
            if (it != ac_opts.end())
            {
                m_accepts.emplace_back(it->second, ac_opts);
            }
        }
    }
};

static void send_no_cache_header(struct mg_connection* conn)
{
    /* Send all current and obsolete cache opt-out directives. */
    mg_response_header_add(conn,
        "Cache-Control",
        "no-cache, no-store, "
        "must-revalidate, private, max-age=0",
        -1);
    mg_response_header_add(conn, "Expires", "0", -1);

    /* Obsolete, but still send it for HTTP/1.0 */
    mg_response_header_add(conn, "Pragma", "no-cache", -1);
}

class OutputStreamCivetWeb : public OutputStream
{
public:
    OutputStreamCivetWeb(mg_connection* conn, bool chunked_transfer)
    {
        m_conn = conn;
        m_output_counter = 0;
        m_chunked_transfer = chunked_transfer;
    }

    ssize_t wtellp() const override
    {
        return static_cast<ssize_t>(m_output_counter);
    }

    using OutputStream::write;

    ssize_t write(const uint8_t* s, size_t count) override
    {
        ssize_t r = -1;

        if (m_chunked_transfer)
        {
            r = mg_send_chunk(m_conn, reinterpret_cast<const char*>(s), static_cast<unsigned int>(count));
            if (r > 0)
                // mg_send_chunk adds size of transport headers, why ?
                r = static_cast<ssize_t>(count);
        }
        else
        {
            r = mg_write(m_conn, reinterpret_cast<const void*>(s), count);
        }

        if (r > 0)
            m_output_counter += static_cast<size_t>(r);

        return r;
    }

    void wfinish() override
    {
        if (m_chunked_transfer)
            mg_send_chunk(m_conn, nullptr, 0U);
    }

protected:
private:
    mg_connection* m_conn;

    // current number of written characters
    size_t m_output_counter;

    // true if http transfer mode is chunked
    bool m_chunked_transfer;
};

class HTTPResponseCivetWeb : public HTTPResponse
{
public:
    HTTPResponseCivetWeb(CivetServer* server, mg_connection* conn) : m_server(server), m_conn(conn)
    {
        m_status_code = 500;
        if (!m_server || !m_conn)
            throw CivetException("Invalid parameter");
    };

    bool add_header(const std::string& name, std::string value, bool overwrite) override
    {
        if (overwrite)
            del_header(name);

        m_header.emplace_back(name, value);

        return true;
    }

    bool add_header(const std::unordered_map<std::string, std::string>& headers, bool overwrite) override
    {
        for (const auto& i : headers)
        {
            add_header(i.first, i.second, overwrite);
        }

        return true;
    }

    bool del_header(const std::string& name) override
    {
        for (auto it = m_header.begin(); it != m_header.end();)
        {
            if (std::ranges::equal(it->first,
                    name,
                    [](const char c1, const char c2)
                    {
                        return std::toupper(c1) == std::toupper(c2);
                    }))
            {
                it = m_header.erase(it);
            }
            else
                ++it;
        }
        return true;
    }

    bool get_header(const std::string& name, std::list<std::string>& value) override
    {
        value.clear();
        for (auto it = m_header.begin(); it != m_header.end(); ++it)
        {
            if (std::ranges::equal(it->first,
                    name,
                    [](const char c1, const char c2)
                    {
                        return std::toupper(c1) == std::toupper(c2);
                    }))
            {
                value.push_back(it->second);
            }
        }
        return value.size() > 0;
    }

    bool exists_header(const std::string& name) override
    {
        for (auto it = m_header.begin(); it != m_header.end(); ++it)
        {
            if (std::ranges::equal(it->first,
                    name,
                    [](const char c1, const char c2)
                    {
                        return std::toupper(c1) == std::toupper(c2);
                    }))
            {
                return true;
            }
        }
        return false;
    }

    std::unique_ptr<OutputStream> begin_transfer() override
    {
        bool chunked_transfer = false;
        if (!exists_header("Content-Length"))
        {
            add_header("Transfer-Encoding", "chunked", true);
            chunked_transfer = true;
        }

        mg_response_header_start(m_conn, m_status_code);
        send_no_cache_header(m_conn);

        for (const auto& i : m_header)
        {
            mg_response_header_add(m_conn, i.first.c_str(), i.second.c_str(), static_cast<int>(i.second.size()));
        }
        mg_response_header_send(m_conn);

        std::unique_ptr<OutputStream> wos = std::make_unique<OutputStreamCivetWeb>(m_conn, chunked_transfer);

        return wos;
    }

    std::unique_ptr<DocumentOutputStream> begin_document_transfer(
        const std::string& container_type, const std::string& content_type) override
    {
        std::unique_ptr<DocumentOutputStream> p;

        if (container_type == "json")
        {
            add_header("Content-Type", content_type, true);
            p = std::make_unique<JsonDocumentOutputStream>(begin_transfer());
        }
        else if (container_type == "application/zip")
        {
            add_header("Content-Type", container_type, true);
            p = std::make_unique<ZipDocumentOutputStream>(begin_transfer());
        }
        else if (container_type == "multipart/related")
        {
            std::string message_boundary = "boundary-somi-webapi";
            add_header("Content-Type", "multipart/related; type=" + content_type + "; boundary=" + message_boundary, true);

            p = std::make_unique<MultipartRelatedDocumentOutputStream>(begin_transfer(), message_boundary);
        }
        else
        {
            add_header("Content-Type", content_type, true);
            p = std::make_unique<SimpleDocumentOutputStream>(begin_transfer());
        }
        return p;
    }

    bool reply(const std::function<std::pair<const void*, size_t>(size_t)>& fBodyData) override
    {
        std::unique_ptr<OutputStream> wos = begin_transfer();

        for (auto p = fBodyData(0); p.first && p.second; p = fBodyData(0))
        {
            ssize_t r = wos->write(reinterpret_cast<uint8_t*>(const_cast<void*>(p.first)), p.second);

            if (r < 0 || (static_cast<size_t>(r)) < p.second)
                return false;
        }

        return true;
    }

    bool reply(std::istream& stream_body, ssize_t body_size) override
    {
        char buf[65536];

        if (body_size > 0)
        {
            add_header("Content-Length", std::to_string(body_size), true);
        }

        size_t body_size_ = static_cast<size_t>(body_size);

        return reply(
            [&buf, &stream_body, &body_size_](size_t weak_chunk_size_limit) -> std::pair<const void*, size_t>
            {
                if (body_size_ == 0 || stream_body.eof())
                    return { NULL, 0 };

                size_t max_read_block_size = sizeof(buf);

                if (weak_chunk_size_limit && weak_chunk_size_limit < max_read_block_size)
                    max_read_block_size = weak_chunk_size_limit;

                if (body_size_ < max_read_block_size)
                    max_read_block_size = body_size_;

                stream_body.read(buf, static_cast<ssize_t>(max_read_block_size));
                auto gcount = stream_body.gcount();
                if (gcount <= 0)
                    return { NULL, 0 };
                body_size_ -= std::min(body_size_, static_cast<size_t>(gcount));
                return { buf, stream_body.gcount() };
            });
    }

    bool reply(const uint8_t* pData, size_t nSize) override
    {
        if (nSize > 0)
        {
            add_header("Content-Length", std::to_string(nSize), true);
        }

        size_t nSize_ = nSize;
        const uint8_t* pData_ = pData;

        return reply(
            [&pData_, &nSize_](size_t weak_chunk_size_limit) -> std::pair<const void*, size_t>
            {
                if (nSize_ == 0)
                    return { NULL, 0 };

                size_t max_read_block_size = nSize_;

                if (weak_chunk_size_limit && weak_chunk_size_limit < max_read_block_size)
                    max_read_block_size = weak_chunk_size_limit;

                nSize_ -= max_read_block_size;

                const uint8_t* p = pData_;
                pData_ += max_read_block_size;

                return { p, max_read_block_size };
            });
    }

    bool reply() override
    {
        // just send status and headers, nothing in body
        return reply(nullptr, 0);
    }

    bool replyJson(const Json::Value& body) override
    {
        Json::StreamWriterBuilder builder;
        try
        {
            if (!exists_header("Content-Type"))
            {
                add_header("Content-Type", "application/json; charset=utf-8", true);
            }

            auto str = Json::writeString(builder, body);

            return HTTPResponse::reply(str);
        }
        catch (const std::exception& e)
        {
        }
        return false;
    }

    bool reportNotFound() override
    {
        status_code(404);
        return HTTPResponse::reply("Not Found"sv);
    }

    bool reportInternalError() override
    {
        status_code(500);
        return HTTPResponse::reply("Internal Error"sv);
    }

    bool reportError(int statusCode, std::string message) override
    {
        status_code(statusCode);
        return HTTPResponse::reply(message);
    }

    bool reportErrorJson(int statusCode, const Json::Value& message) override
    {
        status_code(statusCode);
        return replyJson(message);
    }

protected:
private:
    CivetServer* m_server;
    mg_connection* m_conn;

    std::list<std::pair<std::string, std::string>> m_header;
};

class SocketAPIRequestCivetWeb : public WSRequest
{
public:
    SocketAPIRequestCivetWeb(CivetServer* server, const mg_connection* conn) : m_server(server), m_conn(conn)
    {
        if (!m_server || !m_conn)
            throw CivetException("Invalid parameter");
    }

protected:
private:
    CivetServer* m_server;
    const mg_connection* m_conn;
};

//
class SomiCivetWebHandlerProxy : public CivetHandler
{
public:
    SomiCivetWebHandlerProxy(HTTPServer* handler) : m_handler(handler){};

    ~SomiCivetWebHandlerProxy() override
    {
    }

protected:
    using CivetHandler::handleGet;
    bool handleGet(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kGET, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waGet(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handlePost;
    bool handlePost(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kPOST, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waPost(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handleHead;
    bool handleHead(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kHEAD, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waHead(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handlePut;
    bool handlePut(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kPUT, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waPut(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handleDelete;
    bool handleDelete(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kDELETE, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waDelete(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handleOptions;
    bool handleOptions(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kOPTIONS, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waOptions(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

    using CivetHandler::handlePatch;
    bool handlePatch(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            HTTPRequestCivetWeb req(HTTPRequestMethod::kPATCH, server, conn);
            HTTPResponseCivetWeb rsp(server, conn);
            auto credential = m_handler->credential(req);

            bool r = m_handler->waPatch(*credential, req, rsp);
            m_handler->audit(*credential, req, rsp);
            return r;
        }
        return false;
    }

private:
    HTTPServer* m_handler;
};

class SomiCivetWebSocketHandlerProxy : public CivetWebSocketHandler
{
public:
    SomiCivetWebSocketHandlerProxy(HTTPServer* handler) : m_handler(handler){};

    SomiCivetWebSocketHandlerProxy(const SomiCivetWebSocketHandlerProxy&) = delete;

    SomiCivetWebSocketHandlerProxy& operator=(const SomiCivetWebSocketHandlerProxy&) = delete;

    ~SomiCivetWebSocketHandlerProxy() override
    {
    }

protected:
    bool handleConnection(CivetServer* server, const struct mg_connection* conn) override
    {
        if (m_handler)
        {
            SocketAPIRequestCivetWeb req(server, conn);
            return m_handler->wsConnection(req);
        }
        return CivetWebSocketHandler::handleConnection(server, conn);
    }

    void handleReadyState(CivetServer* server, struct mg_connection* conn) override
    {
        if (m_handler)
        {
            SocketAPIRequestCivetWeb req(server, conn);
            m_handler->wsReadyState(req);
        }
        CivetWebSocketHandler::handleReadyState(server, conn);
    }

    bool handleData(CivetServer* server, struct mg_connection* conn, int bits, char* data, size_t data_len) override
    {
        if (m_handler)
        {
            SocketAPIRequestCivetWeb req(server, conn);
            return m_handler->wsData(req, bits, data, data_len);
        }
        return CivetWebSocketHandler::handleData(server, conn, bits, data, data_len);
    }

    void handleClose(CivetServer* server, const struct mg_connection* conn) override
    {
        if (m_handler)
        {
            SocketAPIRequestCivetWeb req(server, conn);
            m_handler->wsClose(req);
        }
        CivetWebSocketHandler::handleClose(server, conn);
    }

private:
    HTTPServer* m_handler;
};

HTTPServer::HTTPServer() : m_scopes("somi"sv), m_started(false), m_server(nullptr), m_handler(nullptr), m_ws_handler(nullptr)
{
}

HTTPServer::~HTTPServer()
{
    stop();
    free();
}

bool HTTPServer::init()
{
    mg_init_library(0);

    return true;
}

bool HTTPServer::free()
{
    mg_exit_library();

    return true;
}

bool HTTPServer::waGet(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Read))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }

            return h.second.get()->waGet(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waPost(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Write))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }
            else
            {
                if (credential.hasScope(somi::web::SomiDemoScope))
                {
                    return h.second.get()->reportError(rsp,
                        403,
                        "Forbidden",
                        0,
                        "This user is assigned the somi:demo scope, so you does not have write permissions");
                }
            }

            return h.second.get()->waPost(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waHead(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Read))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }

            return h.second.get()->waHead(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waPut(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Write))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }
            else
            {
                if (credential.hasScope(somi::web::SomiDemoScope))
                {
                    return h.second.get()->reportError(rsp,
                        403,
                        "Forbidden",
                        0,
                        "This user is assigned the somi:demo scope, so you does not have write permissions");
                }
            }

            return h.second.get()->waPut(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waDelete(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Write))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }
            else
            {
                if (credential.hasScope(somi::web::SomiDemoScope))
                {
                    return h.second.get()->reportError(rsp,
                        403,
                        "Forbidden",
                        0,
                        "This user is assigned the somi:demo scope, so you does not have write permissions");
                }
            }

            return h.second.get()->waDelete(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waOptions(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Write))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }
            else
            {
                if (credential.hasScope(somi::web::SomiDemoScope))
                {
                    return h.second.get()->reportError(rsp,
                        403,
                        "Forbidden",
                        0,
                        "This user is assigned the somi:demo scope, so you does not have write permissions");
                }
            }

            return h.second.get()->waOptions(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::waPatch(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp)
{
    std::unordered_map<std::string, std::string> params;

    for (const auto& h : m_handlers)
    {
        if (h.first.match(req, params))
        {
            for (const auto& v : params)
            {
                // only proxy can call us, so, we can cast request
                static_cast<const HTTPRequestCivetWeb&>(req).add_param(v.first, v.second);
            }
            static_cast<const HTTPRequestCivetWeb&>(req).path_id(h.first.id());

            if (!h.second.get()->hasAccess(credential, req, somi::access::Permission::Write))
            {
                if (credential.valid())
                {
                    return h.second.get()->reportError(
                        rsp, 403, "Forbidden", 0, "Access denied. You do not have permission to complete this request.");
                }
                else
                {
                    rsp.add_header("Clear-Site-Data", "cookies");
                    return h.second.get()->reportError(
                        rsp, 401, "Unauthorized", 0, req.remote_addr() + "/" + credential.status_description());
                }
            }
            else
            {
                if (credential.hasScope(somi::web::SomiDemoScope))
                {
                    return h.second.get()->reportError(rsp,
                        403,
                        "Forbidden",
                        0,
                        "This user is assigned the somi:demo scope, so you does not have write permissions");
                }
            }

            return h.second.get()->waPatch(credential, req, rsp);
        }
    }
    return false;
}

bool HTTPServer::wsConnection([[maybe_unused]] const WSRequest& req)
{
    return true;
}

void HTTPServer::wsReadyState([[maybe_unused]] const WSRequest& req)
{
}

bool HTTPServer::wsData([[maybe_unused]] const WSRequest& req,
    [[maybe_unused]] int bits,
    [[maybe_unused]] char* data,
    [[maybe_unused]] size_t data_len)
{
    return false;
}

void HTTPServer::wsClose([[maybe_unused]] const WSRequest& req)
{
}

// i don't recommend to play with fire - do not call stop/start multiple times
bool HTTPServer::start(const std::string& domain_name, [[maybe_unused]] unsigned int tcp_port, const std::string& log_path)
{
    if (m_started)
        return false;

    std::vector<std::string> options;

    options.push_back("listening_ports");
#ifdef _MSC_VER
    if (tcp_port)
    {
        options.push_back(domain_name.length() ? domain_name + ":" + std::to_string(tcp_port) : std::to_string(tcp_port));
    }
    else
#endif
    {
        options.push_back(domain_name);
    }
    options.push_back("request_timeout_ms");
    options.push_back("10000");
    // options.push_back("websocket_timeout_ms");
    // options.push_back("10000");
    options.push_back("error_log_file");
    options.push_back(log_path + "/webapi_error.log");
    options.push_back("enable_auth_domain_check");
    options.push_back("no");

    if (domain_name.length() && domain_name[0] == 'x')
    {
        std::string unix_socket_path = domain_name.substr(1, std::string::npos);
        if (unix_socket_path.length())
        {
            struct stat st;
            if (::stat(unix_socket_path.c_str(), &st) == 0)
            {
                ::unlink(unix_socket_path.c_str());
            }
        }
    }

    try
    {
        m_server = reinterpret_cast<void*>(new CivetServer(options));
        m_handler = reinterpret_cast<void*>(new SomiCivetWebHandlerProxy(this));
        m_ws_handler = reinterpret_cast<void*>(new SomiCivetWebSocketHandlerProxy(this));

        (reinterpret_cast<CivetServer*>(m_server))->addHandler("/", reinterpret_cast<SomiCivetWebHandlerProxy*>(m_handler));
        (reinterpret_cast<CivetServer*>(m_server))
            ->addWebSocketHandler("/", reinterpret_cast<SomiCivetWebSocketHandlerProxy*>(m_ws_handler));
    }
    catch (const std::exception& e)
    {
        return false;
    }

    m_started = true;

    return true;
}

bool HTTPServer::stop()
{
    if (!m_started)
        return false;

    if (m_server)
    {
        (reinterpret_cast<CivetServer*>(m_server))->removeHandler("/");
        (reinterpret_cast<CivetServer*>(m_server))->removeWebSocketHandler("/");
        delete reinterpret_cast<CivetServer*>(m_server);
        m_server = nullptr;
    }

    if (m_handler)
    {
        delete reinterpret_cast<SomiCivetWebHandlerProxy*>(m_handler);
        m_handler = nullptr;
    }

    if (m_ws_handler)
    {
        delete reinterpret_cast<SomiCivetWebSocketHandlerProxy*>(m_ws_handler);
        m_ws_handler = nullptr;
    }

    m_handlers.clear();
    m_ws_handlers.clear();

    m_started = false;

    return true;
}

bool HTTPServer::addHandler(RoutePath path, std::unique_ptr<HTTPRequestHandler> handler)
{
    if (!m_started)
        return false;

    m_handlers.emplace_back(path, std::move(handler));

    return true;
}

bool HTTPServer::addWebSocketHandler(RoutePath path, std::unique_ptr<WSRequestHandler> handler)
{
    if (!m_started)
        return false;

    m_ws_handlers.emplace_back(path, std::move(handler));

    return true;
}

}
}