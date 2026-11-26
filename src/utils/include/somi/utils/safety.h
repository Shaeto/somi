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

#ifndef NSSOMI_SAFETY_H
#define NSSOMI_SAFETY_H

#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <mutex>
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
    BrutForceProtection(unsigned int time_frame, unsigned int max_attacks, unsigned int block_interval)
    : m_time_frame(time_frame)
    , m_max_attacks(max_attacks)
    , m_block_interval(block_interval)
    {
    }

    /** сообщаем о попытке атаки со стороны name на ресурс resource
     * @param name     - строка, имя клиента
     * @param resource - строка, имя ресурса
     * @return количество секунд вновь возникшей блокировки или 0 если продолжается старая или отсутствует вовсе
     */
    unsigned int attacked(std::string_view name, std::string_view resource)
    {
        // формируем ключ события по именам атакующего и ресурса
        std::string key = std::string{ resource } + std::string{ name };
        uint64_t now = getUpTimeSeconds();

        std::unique_lock lock(m_mutex);

        // фаза первая - регистрация факта атаки
        // ищем события связанные с ключем
        auto it = m_attacks.find(key);
        if (it == m_attacks.end())
        {
            // это первая атака за последнее время, регистрируем
            it = m_attacks.emplace(key, std::make_pair(0, std::list<second_stat>{ { now, 1 } })).first;
        }
        else
        {
            // регистрируем атаку
            auto& l = it->second.second;
            if (l.empty() || l.front().atime != now)
            {
                // консолидируем все атаки за текущую секунду времени
                l.emplace_front(now, 1);
            }
            else
            {
                // наступила следующая секунда, добавляем ячейку
                l.front().anum++;
            }
        }

        // фаза вторая - вычисление статистики атак в окне
        // вычисляем параметры временного окна
        uint64_t frame_begin = now > m_time_frame ? (now - m_time_frame) : 0;
        unsigned int attacks = 0;

        // считаем сколько было атак в окне
        auto& l = it->second.second;
        for (auto jt = l.begin(); jt != l.end();)
        {
            if (jt->atime >= frame_begin)
            {
                attacks += jt->anum;
                jt++;
            }
            else
            {
                // все что вне окна нас уже никогда не заинтересует, удаляем
                jt = l.erase(jt);
            }
        }

        if (now < it->second.first)
            // предыдущая блокировка все еще действует
            return 0;

        if (attacks >= m_max_attacks)
        {
            // блокируем доступ на время окна
            it->second.first = now + m_block_interval;

            return m_block_interval;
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

        return static_cast<unsigned int>(blocked_until - now);
    }

protected:
private:
    mutable std::shared_mutex m_mutex;

    /// временное окно в котором учитываем атаки (сек)
    unsigned int m_time_frame;

    /// максимальное количество атак допустимое в окне
    unsigned int m_max_attacks;

    /// длина блокировки в секундах
    unsigned int m_block_interval;

    // структура учета количества атак за единицу времени
    // единицей выбрана секунда
    struct second_stat
    {
        // время регистрации атак округленное до секунд
        uint64_t atime;
        // количество атак в секундном интервале
        unsigned int anum;
    };
    /// ["ключ доступа"] = {<время окончания блокировки>, <список времён атак>}
    /// ключ сформирован как сумма "имя ресурса" + "имя_клиента"
    std::unordered_map<std::string, std::pair<uint64_t, std::list<second_stat>>> m_attacks;
};

}
}
#endif  // NSSOMI_SAFETY_H