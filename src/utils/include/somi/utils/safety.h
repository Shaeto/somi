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

#ifndef NSSOMI_SAFETY_H
#define NSSOMI_SAFETY_H

#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <shared_mutex>

#include <somi/utils/utils.h>

namespace somi
{

namespace net
{

// класс защиты ресурса от атаки методом перебора параметров доступа (имя, пароль и т д)
// MT-безопасен
class BrutForceProtection
{
public:
    BrutForceProtection(unsigned int time_frame, unsigned int max_attacks)
    : m_time_frame(time_frame)
    , m_max_attacks(max_attacks)
    {
    }

    /** сообщаем о попытке атаки со стороны name на ресурс resource
     * @param name     - строка, имя клиента
     * @param resource - строка, имя ресурса
     * @return количество секунд вновь возникшей блокировки или 0 если продолжается старая или отсутствует вовсе
     */
    unsigned int attacked(std::string_view name, std::string_view resource)
    {
        std::string key = std::string{ resource } + std::string{ name };
        uint64_t now = getUpTimeSeconds();

        std::unique_lock lock(m_mutex);

        auto it = m_attacks.find(key);

        if (it == m_attacks.end())
        {
            // это первая атака за последнее время, регистрируем
            it = m_attacks.emplace(key, std::make_pair(0, (std::list<uint64_t>){ now })).first;
        }
        else
        {
            // регистрируем атаку
            it->second.second.push_front(now);
        }

        // начало временного окна
        uint64_t frame_begin = now > m_time_frame ? (now - m_time_frame) : 0;
        unsigned int attacks = 0;

        // считаем сколько было атак в окне
        for (auto jt = it->second.second.begin(); jt != it->second.second.end();)
        {
            if (*jt >= frame_begin)
            {
                attacks++;
                jt++;
            }
            else
            {
                // все что вне окна нас уже не интересует
                jt = it->second.second.erase(jt);
            }
        }

        if (now < it->second.first)
            // предыдущая блокировка все еще действует
            return 0;

        if (attacks >= m_max_attacks)
        {
            // блокируем доступ на время окна
            it->second.first = now + m_time_frame;

            return m_time_frame;
        }

        return 0;
    }

    /** проверка заблокирован ли доступ к ресурсу resource для клиента name ?
     * @param name     - строка, имя клиента
     * @param resource - строка, имя ресурса
     * @return 0 если блокировки нет или количество секунд на которое ресурс заблокирован
     */
    unsigned int blocked(std::string_view name, std::string_view resource)
    {
        std::string key = std::string{ resource } + std::string{ name };

        {
            // фаза первая, проверяем есть ли запись об атаках
            std::shared_lock lock(m_mutex);

            auto it = m_attacks.find(key);

            if (it == m_attacks.end())
                return 0;
        }

        // фаза вторая, время решать что делать
        std::unique_lock lock(m_mutex);

        auto it = m_attacks.find(key);

        if (it == m_attacks.end())
            return 0;

        uint64_t blocked_until = it->second.first;
        uint64_t now = getUpTimeSeconds();

        if (blocked_until == 0)
            // блокировки нет, пока в наличии только статистика
            return 0;

        if (blocked_until <= now)
        {
            // время блокировки вышло, удаляем всю запись
            m_attacks.erase(it);
            return 0;
        }

        return blocked_until - now;
    }

protected:
private:
    mutable std::shared_mutex m_mutex;

    /// временное окно в котором учитываем атаки
    unsigned int m_time_frame;

    /// максимальное количество атак допустимое в окне
    unsigned int m_max_attacks;

    /// ["ключ доступа"] = {<время окончания блокировки>, <список времён атак>}
    /// ключ сформирован как сумма "имя ресурса" + "имя_клиента"
    std::unordered_map<std::string, std::pair<uint64_t, std::list<uint64_t>>> m_attacks;
};

}
}
#endif  // NSSOMI_SAFETY_H