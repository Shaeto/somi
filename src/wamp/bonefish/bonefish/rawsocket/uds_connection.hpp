/**
 *  Copyright (C) 2015 Topology LP
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 */

#ifndef BONEFISH_UDS_CONNECTION_HPP
#define BONEFISH_UDS_CONNECTION_HPP

#include <bonefish/rawsocket/rawsocket_connection.hpp>

#include <boost/asio/buffer.hpp>
#include <boost/asio/local/stream_protocol.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>
#include <boost/asio/use_future.hpp>

namespace bonefish
{

class uds_connection : public rawsocket_connection
{
public:
    uds_connection(boost::asio::io_context& io_service, boost::asio::local::stream_protocol::socket&& socket);
    virtual ~uds_connection() override;

    virtual void async_read(void* data, size_t length, const read_handler& handler) override;

    virtual void write(
        const void* data, size_t length, std::chrono::milliseconds timeout, boost::system::error_code& error_code) override;

    std::future<void> async_close() override;

    virtual std::string get_remote_addr() const override;

private:
    boost::asio::io_context& m_io_service;
    boost::asio::local::stream_protocol::socket m_socket;
};

inline uds_connection::uds_connection(boost::asio::io_context& io_service, boost::asio::local::stream_protocol::socket&& socket)
: rawsocket_connection()
, m_io_service(io_service)
, m_socket(std::move(socket))
{
    auto secs = std::chrono::duration_cast<std::chrono::seconds>(m_send_timeout);
    auto usecs = std::chrono::duration_cast<std::chrono::microseconds>(m_send_timeout - secs);

    struct timeval tv;
    tv.tv_sec = static_cast<time_t>(secs.count());
    tv.tv_usec = static_cast<suseconds_t>(usecs.count());

    setsockopt(m_socket.native_handle(), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

inline uds_connection::~uds_connection()
{
    if (m_socket.is_open())
    {
        m_socket.close();
    }
}

inline void uds_connection::async_read(void* data, size_t length, const read_handler& handler)
{
    boost::asio::async_read(m_socket, boost::asio::buffer(data, length), handler);
}

inline void uds_connection::write(
    const void* data, size_t length, std::chrono::milliseconds timeout, boost::system::error_code& error_code)
{
    boost::asio::write(m_socket, boost::asio::buffer(data, length), error_code);
}

std::future<void> uds_connection::async_close()
{
    if (m_socket.is_open())
    {
        boost::system::error_code ec;
        // m_socket.cancel(ec);
        m_socket.close(ec);
    }

    std::promise<void> prom;
    prom.set_value();
    return prom.get_future();
}

std::string uds_connection::get_remote_addr() const
{
    boost::system::error_code ec;
    auto ep = m_socket.remote_endpoint(ec);
    if (ec)
        return "";
    return ep.path();
}

}  // namespace bonefish

#endif  // BONEFISH_UDS_CONNECTION_HPP
