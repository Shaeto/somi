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

namespace somi
{

namespace wamp
{

template<typename... Args>
inline boost::future<void> client::safe_publish(const std::string& topic, Args&&... args)
{
    if (!m_is_joined)
    {
        boost::promise<void> p;
        p.set_exception(std::make_exception_ptr(autobahn::no_session_error()));
        return p.get_future();
    }

    try
    {
        std::tuple<Args...> arguments(std::forward<Args>(args)...);

        // Отправляем публикацию
        return m_session->publish(make_topic(topic), arguments)
            .then(
                [this, topic](boost::future<void> fut)
                {
                    try
                    {
                        fut.get();
                    }
                    catch (const autobahn::no_session_error& e)
                    {
                        handle_disconnect("Publish to " + topic + " failed: No session.");
                        throw;
                    }
                    catch (const autobahn::no_transport_error& e)
                    {
                        handle_disconnect("Publish to " + topic + " failed: No transport.");
                        throw;
                    }
                    catch (const std::exception& e)
                    {
                        _somiVLOG_ERR("[WAMP Error] publishing %s, %s", topic.c_str(), e.what());
                        throw;
                    }
                });
    }
    catch (const std::exception& e)
    {
        boost::promise<void> p;
        p.set_exception(std::current_exception());
        return p.get_future();
    }
}

template<typename... Args>
inline boost::future<autobahn::wamp_call_result> client::safe_call(const std::string& procedure, Args&&... args)
{
    if (!m_is_joined)
    {
        // Возвращаем фьючерс, сразу содержащий исключение
        boost::promise<autobahn::wamp_call_result> p;
        p.set_exception(std::make_exception_ptr(autobahn::no_session_error()));
        return p.get_future();
    }

    try
    {
        // Формируем аргументы для WAMP
        std::tuple<Args...> arguments(std::forward<Args>(args)...);

        // 2. Делаем вызов и перехватываем возможные ошибки самого транспорта
        return m_session->call(make_topic(procedure), arguments)
            .then(
                [this, procedure](boost::future<autobahn::wamp_call_result> fut)
                {
                    try
                    {
                        // Возвращаем результат дальше по цепочке
                        return fut.get();
                    }
                    catch (const autobahn::no_session_error& e)
                    {
                        handle_disconnect("Call (" + procedure + ") failed: No WAMP session.");
                        throw;
                    }
                    catch (const autobahn::no_transport_error& e)
                    {
                        handle_disconnect("Call (" + procedure + ") failed: No underlying transport.");
                        throw;
                    }
                    catch (const std::exception& e)
                    {
                        // Сюда прилетят и ошибки от самого удаленного метода (WAMP error)
                        somiVLOG_ERR("[WAMP Error] in procedure %s: %s ", procedure.c_str(), e.what());
                        throw;
                    }
                });
    }
    catch (const std::exception& e)
    {
        // Защита на случай, если сама обертка call() выбросит синхронное исключение
        boost::promise<autobahn::wamp_call_result> p;
        p.set_exception(std::current_exception());
        return p.get_future();
    }
}

}  // namespace wamp
}  // namespace somi
