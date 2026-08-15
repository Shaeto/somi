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
        return m_session->publish(m_topic_prefix + topic, arguments)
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
        return m_session->call(m_topic_prefix + procedure, arguments)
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
