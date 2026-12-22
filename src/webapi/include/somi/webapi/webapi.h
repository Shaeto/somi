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

#ifndef NSSOMI_WEB_H
#define NSSOMI_WEB_H

#include <string>
#include <unordered_map>
#include <vector>
#include <list>
#include <utility>
#include <functional>

// выключаем для GCC из за ложного срабатывания
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include <regex>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include <json/value.h>

#include <somi/auth/access.h>
#include <somi/webapi/webstream.h>

enum class HTTPRequestMethod
{
    kANY,
    kGET,
    kPOST,
    kPUT,
    kPATCH,
    kHEAD,
    kDELETE,
    kOPTIONS
};

namespace somi
{

namespace web
{

std::string_view to_string_view(HTTPRequestMethod method);
std::string to_string(HTTPRequestMethod method);

class HTTPRequest
{
public:
    typedef struct
    {
        std::string path;
        std::string type;
        size_t size;
        uint8_t* data;
    } multipart_content_t;

    virtual ~HTTPRequest()
    {
    }

    /** Get the value of particular HTTP header.
     * @param name - the key to search for
     * @param value - the destination string
     * @param occurrence - the occurrence of the selected name in the query (0 based).
     * @return true if key was found
     */
    virtual bool header(const std::string& name, std::string& value, size_t occurrence = 0) const = 0;

    std::string header(const std::string& name, size_t occurrence = 0) const
    {
        std::string value;
        header(name, value, occurrence);
        return value;
    }

    /** Return parameter value by name
     * @param name - the key to search for
     * @param value - the destination string
     * @return true if key was found
     */
    virtual bool param(const std::string& name, std::string& value) const = 0;

    /** Return parameter value by name
     * @param name - the key to search for
     * @return string - value of the key
     */
    std::string param(const std::string& name) const
    {
        std::string value;
        param(name, value);
        return value;
    }

    /** Return parameter values by name
     * @param name - the key to search for
     * @param value - the destination array
     * @return true if key was found
     */
    virtual bool param(const std::string& name, std::vector<std::string>& value) const = 0;

    /** Return all parameters
     * @return nothing - parameters hash map
     */
    virtual const std::unordered_map<std::string, std::vector<std::string>>& param() const = 0;

    /** Return value of the message cookie
     * @param name - the cookie name to search for
     * @param value - the destination string
     * @return true if cookie was found
     */
    virtual bool cookie(const std::string& name, std::string& value) const = 0;

    /** Return pre-parsed Accept header(s)
     * [
     *   "mime/type" = {
     *     "option1" = "....", ...
     *   }, ...
     * ]
     */
    virtual const std::vector<std::pair<std::string, std::unordered_map<std::string, std::string>>>& accept() const = 0;

    /** Validates if caller can accept document
     * @param content_type - content type of the document
     * @param content_options - optional list of the document type options
     * @return true if web client can accept such document
     */
    bool accept(const std::string& content_type, const std::vector<std::pair<std::string, std::string>>& content_options) const;

    /** Returns list of options for matching mime types from Accept header
     * @param content_type - content type for matching
     * @param content_options - optional list of preferences for matching (for example content_type = "multipart/related"
     * content_options = { "type", "application/dicom" }
     * @return array of matched mime type preferences
     */
    std::vector<std::unordered_map<std::string, std::string>> accepts(
        const std::string& content_type, const std::vector<std::pair<std::string, std::string>>& content_options) const;

    /** Decode JSON message body directly using JSONCPP if possible
     */
    virtual Json::Value json() const = 0;

    /** Return request path identifier (optional)
     */
    virtual int path_id() const = 0;

    /** Return request METHOD
     */
    virtual HTTPRequestMethod method() const = 0;

    /** Return request protocol
     */
    virtual const std::string& protocol() const = 0;

    /** Return the original host requested by the client
     */
    virtual const std::string& host() const = 0;

    /** Return request URI
     * for example: /api/storages/default/rs/studies/1.2.3.4.5/routed
     */
    virtual const std::string& uri() const = 0;

    /** Return the client user name
     */
    virtual const std::string& remote_user() const = 0;

    /** Return the IP address of the client
     */
    virtual const std::string& remote_addr() const = 0;

    /** check if the current session is using SSL
     */
    virtual bool isSSL() const = 0;

    /** get request content length
     */
    virtual ssize_t content_length() const = 0;

    /** get request content
     */
    virtual size_t content(std::string& sContent, size_t nMaxLen = 0) const = 0;

    /** get request multi-part content
     */
    virtual size_t content(std::vector<multipart_content_t>& vContent,
        std::string& sReport,
        const std::function<std::string()>& fGetFileName) const = 0;

    /** Make and return a raw input stream
     */
    virtual std::unique_ptr<InputStream> begin_transfer() const = 0;

    /** Make and return a document container streamer
     * @param container_type - return type of the container, for example application/zip for zip, multipart/related
     * @param content_type - return type of the document, for example application/json or application/dicom, ...
     * @return pointer to the streamer instance
     */
    virtual std::unique_ptr<DocumentInputStream> begin_document_transfer(
        std::string& container_type, std::string& content_type) const = 0;

    /** get information about request
     * @return string describing request headers and parameters
     */
    virtual std::string info() const;

protected:
private:
};

/*
How to use HTTPResponse:

// Send text/plain
{
    HTTPResponse rsp;

    rsp.status_code(200);
    rsp.reply("Hello World!");
}

// Send text/html
{
    HTTPResponse rsp;

    rsp.status_code(200);
    rsp.add_header("content-type", "text/html");
    rsp.reply("<html>Hello World!</html>");
}

// Send application/json
{
    HTTPResponse rsp;
    Json::Value json;

    rsp.status_code(200);
    rsp.replyJson(json);
}

// Send memory buffer
{
    HTTPResponse rsp;
    unit8_t data[1000];

    rsp.status_code(200);
    rsp.add_header("content-type", "application/octet-stream");
    rsp.add_header("authorization" "Bearer HelloWorld");
    rsp.reply(data, sizeof(data));
}

// Send istream
{
    HTTPResponse rsp;
    std::ifstream ifs;

    ifs.open("test.txt", std::ifstream::in);

    rsp.status_code(200);
    rsp.add_header("content-type", "application/octet-stream");
    rsp.reply(ifs);
}

// Send dynamic data using lambda function
// In this example we send multipart/related
{
    HTTPResponse rsp;

    rsp.status_code(200);
    rsp.add_header("content-type", "Content-Type: multipart/related; type=application/dicom; boundary=example-1");
    // i recommend do not set content-length - handler will switch to chunked transfer mode

    int i = 0; // loop iterator
    _data_source_ parts; // documents source
    enum { part_header, part_body, part_footer, part_finish } stage = part_header; // current state of transfer
    std::string tmp_str;

    if (parts.count() == 0) {
        // no parts for output
        return ;
    }

    // capture THIS to have possibility use _deVLOG_.. etc class methods
    // capture i by ref for looping
    // capture parts by ref as a data source
    // capture stage by ref to keep current state of the part transfer
    // weak_chunk_size_limit is an input parameter containing weak request for the packet max size, it is optional
    // function should return pairs pointing to data buffers or empty pair to finish transfer

    return rsp.reply([this, &i, &parts, &stage](size_t weak_chunk_size_limit)->std::pair<const void *, size_t>
        {
            // check if we have more parts

            switch (stage) {
            case part_header:
                // header for document #i
                tmp_str = "--example-1\r\nContent-Type: application/dicom\r\n\r\n";
                stage = part_body;
                return { tmp_str.c_str(), tmp_str.size() };
            case part_body:
                _document_ref_ part = parts.get(i);
                i++;
                if (i >= parts.count()) {
                    stage = part_footer
                else
                    stage = part_header;
                return { part.data_ptr(), part.data_size() };
            case part_footer:
                stage = part_finish;
                tmp_str = "--example-1--";
                return { tmp_str.c_str(), tmp_str.size() };
            case part_finish:
                return { nullptr, 0 };
            };

        });
}

// Reply error + text/plain body message
{
    HTTPResponse rsp;

    rsp.reportError(400, "objectUID is REQUIRED parameter");
}

// Reply error + application/json body message
{
    HTTPResponse rsp;
    Json::Value json;

    json["error"] = "objectUID is REQUIRED parameter";
    rsp.reportErrorJson(400, json);
}

// Simple error status
{
    HTTPResponse rsp;

    rsp.status_code(555);
    rsp.reply();
}

*/

class HTTPResponse
{
public:
    virtual ~HTTPResponse()
    {
    }

    /** set HTTP reponse status code (e.g., 200 for "OK")
     */
    bool status_code(int status)
    {
        m_status_code = status;
        return true;
    }

    /** set HTTP reponse status code
     */
    int status_code() const
    {
        return m_status_code;
    }

    /** set HTTP reponse status message (e.g. "OK")
        this is optional configuration method and can be ommited
    */
    bool status_message(const std::string& message)
    {
        m_status_message = message;
        return true;
    }

    /** get HTTP status reponse message
     */
    const std::string& status_message() const
    {
        return m_status_message;
    }

    /** Add a new HTTP response header
     */
    virtual bool add_header(const std::string& name, std::string value, bool overwrite = true) = 0;

    /** Add a set of new HTTP response headers
     */
    virtual bool add_header(const std::unordered_map<std::string, std::string>& headers, bool overwrite = true) = 0;

    /** Find by name and return all values of the response header field
     */
    virtual bool get_header(const std::string& name, std::list<std::string>& value) = 0;

    /** Checks if required header field exists
     */
    virtual bool exists_header(const std::string& name) = 0;

    /** Remove an existing header(s) from HTTP response
     */
    virtual bool del_header(const std::string& name) = 0;

    /** Make and return a raw output stream
     */
    virtual std::unique_ptr<OutputStream> begin_transfer() = 0;

    /** Make and return a document container streamer
     * @param container_type - defines type of the container, for example application/zip for zip, multipart/related for MIME
     * Multipart/Related you can use simple container types for example application/json in this case function create plain
     * document streamer
     * @param content_type - defines type of the documents, for example application/json or application/dicom, ...
     * @return pointer to the streamer instance
     */
    virtual std::unique_ptr<DocumentOutputStream> begin_document_transfer(
        const std::string& container_type, const std::string& content_type) = 0;

    /**
        Sends HTTP response using the body data supplying function
        fBodyData must return <NULL, 0> to signal about end of the stream
    */
    virtual bool reply(const std::function<std::pair<const void*, size_t>(size_t)>& fBodyData) = 0;

    /**
        Sends HTTP response using the body data stream
        Use body_size >= 0 to limit the body size or -1 to send all available data
    */
    virtual bool reply(std::istream& stream_body, ssize_t body_size = -1) = 0;

    /**
        Sends HTTP response using current headers and body from data buffer
    */
    virtual bool reply(const uint8_t* pData, size_t nSize) = 0;

    /** Sends HTTP response, headers and empty body
     */
    virtual bool reply() = 0;

    /** Sends HTTP response headers and body
        Set Content-Length header field
    */
    bool reply(std::string_view body)
    {
        if (body.size() && !exists_header("Content-Type"))
        {
            add_header("Content-Type", "text/plain; charset=utf-8", false);
        }
        return reply(reinterpret_cast<const uint8_t*>((body.data())), body.size());
    }

    bool reply(const std::string& body)
    {
        if (body.size() && !exists_header("Content-Type"))
        {
            add_header("Content-Type", "text/plain; charset=utf-8", false);
        }
        return reply(reinterpret_cast<const uint8_t*>((body.data())), body.size());
    }

    /** Sends json document
        Set Content-Type and Content-Length header fields
    */
    virtual bool replyJson(const Json::Value& body) = 0;

    /**
        Sends HTTP response with status code 404 and empty body
    */
    virtual bool reportNotFound() = 0;

    /**
        Sends HTTP response with status code 500 and empty body
    */
    virtual bool reportInternalError() = 0;

    /**
        Sends HTTP response with status code from statusCode and text body from message parameter
    */
    virtual bool reportError(int statusCode, std::string message = "") = 0;

    /**
        Sends HTTP response with status code from statusCode and json body from message parameter
    */
    virtual bool reportErrorJson(int statusCode, const Json::Value& message) = 0;

protected:
    int m_status_code;
    std::string m_status_message;

private:
};

class HTTPRequestHandler
{
public:
    virtual ~HTTPRequestHandler()
    {
    }

    virtual bool waGet([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waPost([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waHead([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waPut([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waDelete([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waOptions([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }
    virtual bool waPatch([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] HTTPResponse& rsp)
    {
        return false;
    }

    virtual const somi::access::Scopes& scopes() const = 0;

    virtual bool hasAccess(
        const somi::access::Credential& credential, const HTTPRequest& req, somi::access::Permission permission) const;

protected:
    friend class HTTPServer;

    /**
     * Reports errors within the API by creating and sending a JSON error response.
     * Logs the error information using an internal logging system.
     * @param rsp - input/output, reference to the web API response object to which the error information is added.
     * @param status_code - input, HTTP status code to be set for the error response.
     * @param text - input, descriptive text of the error.
     * @param err_code - input, optional, specific error code for further categorization of the error (default is 0).
     * @param detail - input, optional, detailed description providing more context about the error.
     * @return true if the error is reported successfully, otherwise false.
     */
    virtual bool reportError(
        HTTPResponse& rsp, int status_code, const std::string& text, int err_code = 0, std::string detail = "")
    {
        Json::Value rsp_json;
        rsp_json["error"]["message"] = text;
        if (err_code)
            rsp_json["error"]["code"] = err_code;
        if (detail.size())
            rsp_json["error"]["details"] = detail;

        return rsp.reportErrorJson(status_code, rsp_json);
    }

    /**
     * Reports on user actions on data.
     * Generates a message based on the provided parameters.
     * @param credential - input, user identity
     * @param from - input, reference to the original data
     * @param to   - input, reference to the new data
     */
    void audit(const somi::access::Credential& credential,
        const HTTPRequest& req,
        const std::string& subject,
        const Json::Value& from,
        const Json::Value& to) const;

    /** writes audit message to log
     * @param message - input, a text message
     */
    virtual void audit(std::string_view message) const = 0;

private:
};

class WSRequest
{
public:
    virtual ~WSRequest()
    {
    }

protected:
private:
};

class WSRequestHandler
{
public:
    virtual ~WSRequestHandler()
    {
    }

    virtual bool wsConnection(const WSRequest& req) = 0;
    virtual void wsReadyState(const WSRequest& req) = 0;
    virtual bool wsData(const WSRequest& req, int bits, char* data, size_t data_len) = 0;
    virtual void wsClose(const WSRequest& req) = 0;

protected:
private:
};

class RoutePath
{
public:
    RoutePath(std::string uri,
        std::vector<HTTPRequestMethod> methods,
        std::unordered_map<std::string, std::string> params,
        int path_id = 0);

    // validate http request by the routing path
    bool match(const HTTPRequest& req, std::unordered_map<std::string, std::string>& results) const;

    // return the routing path identifier (optional)
    int id() const
    {
        return m_path_id;
    }

protected:
    // build and cache regular expression defining the routing path
    void compile();

private:
    // optional route path identifier
    int m_path_id;

    // all parts of the rest path (/1/2/3/4/5)
    std::vector<std::pair<std::string, std::string>> m_placeholders;
    // only parametric parts of the path
    std::vector<std::string> m_path_params;
    // list of the matched methods
    std::vector<HTTPRequestMethod> m_methods;
    // regular expression defining the routing path
    std::regex m_regexp;
};

class HTTPServer : protected HTTPRequestHandler, protected WSRequestHandler
{
    friend class SomiCivetWebHandlerProxy;
    friend class SomiCivetWebSocketHandlerProxy;

public:
    HTTPServer();
    ~HTTPServer() override;

    bool start(const std::string& domain_name, unsigned int tcp_port, const std::string& log_path);
    bool stop();

    static bool init();
    static bool free();

    // Add handler by URI pattern
    //
    // By default it will be used as PREFIX of URI
    // "/api/router/method1" will be matched
    // as for "/api/router/method1" as for "/api/router/method1/funct1"
    //
    // Be carefully in case of adding a few URI for one handler
    //     addHandler("api/router/method1", handler);
    //     addHandler("api/router/method1/funct1", handler);
    // Result will be undefined because both of URI patterns can applay for one real URI
    // and will be used the first matched URI!
    // It's recomended to use symbol '$' at the end of string to prevent this case:
    //     addHandler("api/router/method1$", handler);
    //     addHandler("api/router/method1/funct1$", handler);
    //
    // URI can use named param like "api/router/method1/{param1}$"
    bool addHandler(RoutePath path, std::unique_ptr<HTTPRequestHandler> handler);

    // Добавить обработчик WebSocket
    // TODO: кандидат на удаление в связи с переходом на WAMP протокол
    bool addWebSocketHandler(RoutePath path, std::unique_ptr<WSRequestHandler> handler);

protected:
    // методы обработки HTTP запросов
    bool waGet(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waPost(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waHead(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waPut(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waDelete(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waOptions(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;
    bool waPatch(const somi::access::Credential& credential, const HTTPRequest& req, HTTPResponse& rsp) override;

    // методы обработки Web Socket запросов
    bool wsConnection(const WSRequest& req) override;
    void wsReadyState(const WSRequest& req) override;
    bool wsData(const WSRequest& req, int bits, char* data, size_t data_len) override;
    void wsClose(const WSRequest& req) override;

    // методы проверки прав клиента
    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    using HTTPRequestHandler::audit;

    virtual void audit([[maybe_unused]] const somi::access::Credential& credential,
        [[maybe_unused]] const HTTPRequest& req,
        [[maybe_unused]] const HTTPResponse& rsp) const
    {
    }

    virtual std::unique_ptr<somi::access::Credential> credential([[maybe_unused]] const HTTPRequest& req) const
    {
        return std::make_unique<somi::access::Credential>();
    }

private:
    somi::access::Scopes m_scopes;

    bool m_started;

    void* m_server;

    void* m_handler;
    void* m_ws_handler;

    // зарегистрированные обработчики HTTP запросов
    std::vector<std::pair<RoutePath, std::unique_ptr<HTTPRequestHandler>>> m_handlers;

    // активные обработчики WS сессии
    std::vector<std::pair<RoutePath, std::unique_ptr<WSRequestHandler>>> m_ws_handlers;
};

}
}
#endif