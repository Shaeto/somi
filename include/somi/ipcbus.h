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

#ifndef NSSOMI_MESSAGEBUS_H
#define NSSOMI_MESSAGEBUS_H

#include <functional>
#include <queue>
#include <unordered_map>
#include <mutex>
#include <memory>
#include <thread>
#include <condition_variable>
#include <atomic>
#include <cstring>

// it is a simple message routing bus for router core
namespace NovsysIPC
{
class Message
{
public:
    Message(const std::string& sender, const std::string& receiver, const std::string& event)
    {
        m_strMessageSender = sender;
        m_strMessageReceiver = receiver;
        m_strMessageEvent = event;
    }

    virtual ~Message()
    {
    }

    const std::string& sender() const
    {
        return m_strMessageSender;
    }

    const std::string& receiver() const
    {
        return m_strMessageReceiver;
    }

    const std::string& event() const
    {
        return m_strMessageEvent;
    }

private:
    std::string m_strMessageSender;
    std::string m_strMessageReceiver;
    std::string m_strMessageEvent;
};

class Bus
{
public:
    Bus() : m_stopped(false)
    {
    }

    ~Bus()
    {
        stop();
    }

    // start manager
    void start()
    {
        m_stopped = false;
        m_th.reset(new std::thread(
            [this]()
            {
                run();
            }));
    }

    void stop()
    {
        m_stopped = true;
        if (m_th && m_th->joinable())
        {
            m_cv.notify_one();
            m_th->join();
        }
    }

    bool addListener(std::string name, std::function<void(const Message&)> messageReceiver)
    {
        std::lock_guard<std::mutex> guard(m_mutex);

        if (m_listeners.find(name) != m_listeners.end())
            return false;

        m_listeners[name] = messageReceiver;

        return true;
    }

    bool removeListener(std::string name)
    {
        std::lock_guard<std::mutex> guard(m_mutex);

        auto it = m_listeners.find(name);
        if (it == m_listeners.end())
            return false;

        m_listeners.erase(it);

        return true;
    }

    void sendMessage(Message message)
    {
        {
            std::lock_guard<std::mutex> guard(m_mutex);

            m_messages.push(message);
        }
        m_cv.notify_one();
    }

protected:
    void notify()
    {
        while (!m_messages.empty())
        {
            const auto& message = m_messages.front();

            size_t wildcard_pos = message.receiver().find('*');
            if (wildcard_pos != std::string::npos)
            {
                // this is broadcast message
                // get sender to skip it
                auto sender_pos = m_listeners.find(message.sender());
                for (auto iter = m_listeners.begin(); iter != m_listeners.end(); iter++)
                {
                    // do not broadcast event to sender
                    if (sender_pos != iter)
                    {
                        if (wildcard_pos == 0 || !std::strncmp(message.receiver().c_str(), iter->first.c_str(), wildcard_pos))
                            (iter->second)(message);
                    }
                }
            }
            else
            {
                auto iter = m_listeners.find(message.receiver());
                if (iter != m_listeners.end())
                {
                    (iter->second)(message);
                }
            }

            m_messages.pop();
        }
    }

    virtual void run()
    {
        while (!m_stopped)
        {
            {
                using namespace std::chrono_literals;

                std::unique_lock<std::mutex> lk(m_mutex);
                m_cv.wait_for(lk, 300ms);
            }
            if (!m_stopped)
                notify();
        }
    }

private:
    std::mutex m_mutex;
    std::unique_ptr<std::thread> m_th;
    std::condition_variable m_cv;
    std::atomic<bool> m_stopped;

    std::unordered_map<std::string, std::function<void(const Message&)>> m_listeners;
    std::queue<Message> m_messages;
};

class Node
{
public:
    explicit Node(std::string name, Bus& bus)
    {
        m_ipc_bus_listener_started = false;
        m_ipc_bus_listener_name = name;
        m_ipc_bus = &bus;
        m_ipc_bus_listener_func = get_bus_default_notify_func();
    }

    explicit Node(std::function<void(const Message&)> F, std::string name, Bus& bus)
    {
        m_ipc_bus_listener_started = false;
        m_ipc_bus_listener_name = name;
        m_ipc_bus = &bus;
        m_ipc_bus_listener_func = F;
    }

    const std::string& ipc_listener_name() const
    {
        return m_ipc_bus_listener_name;
    }

    virtual ~Node()
    {
        stop_bus_listener();
    }

    bool start_bus_listener()
    {
        if (m_ipc_bus_listener_started)
            return false;

        m_ipc_bus_listener_started = true;

        if (m_ipc_bus && m_ipc_bus_listener_func)
            return m_ipc_bus->addListener(ipc_listener_name(), m_ipc_bus_listener_func);

        return false;
    }

    bool stop_bus_listener()
    {
        if (!m_ipc_bus_listener_started)
            return false;

        m_ipc_bus_listener_started = false;

        if (m_ipc_bus)
            return m_ipc_bus->removeListener(ipc_listener_name());

        return false;
    }

protected:
    virtual void on_bus_notify(const Message& message)
    {
    }

private:
    bool m_ipc_bus_listener_started;

    std::string m_ipc_bus_listener_name;

    Bus* m_ipc_bus;

    std::function<void(const Message&)> m_ipc_bus_listener_func;

    std::function<void(const Message&)> get_bus_default_notify_func()
    {
        auto messageListener = [=](const Message& message) -> void
        {
            this->on_bus_notify(message);
        };
        return messageListener;
    }
};

}
#endif
