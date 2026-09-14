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

#ifndef NSSOMI_BASE_DEQUEUE_H
#define NSSOMI_BASE_DEQUEUE_H

#include <deque>
#include <string>
#include <string_view>
#include <cstring>

namespace somi
{

// buffered double ended queue
class dequeue
{
public:
    dequeue()
    {
        m_front_pos = 0;
        m_cached_size = 0;
    }

    // Test if queue is empty
    bool empty() const noexcept
    {
        return m_deque.empty();
    }

    // clear the queue
    void clear()
    {
        m_front_pos = 0;
        m_cached_size = 0;
        m_deque.clear();
    }

    // Return length of data in the queue
    size_t size() const noexcept
    {
        return m_cached_size;
    }

    // pop all bytes from queue and return as string
    std::string to_string() noexcept
    {
        return pop_front(size());
    }

    // adds a data buffer to the end
    void push_back(const void* buf, size_t size)
    {
        if (size == 0)
            return;
        m_deque.emplace_back(reinterpret_cast<const char*>(buf), size);
        m_cached_size += m_deque.back().length();
    }

    // adds a data buffer to the end
    void push_back(std::string&& str)
    {
        if (str.empty())
            return;
        m_deque.emplace_back(str);
        m_cached_size += str.length();
    }

    // adds a data buffer to the end
    void push_back(std::string_view str)
    {
        if (str.empty())
            return;
        m_deque.emplace_back(str);
        m_cached_size += str.length();
    }

    // removes size bytes from the begin of the queue
    // stores data to client buffer if it provided
    size_t pop_front(void* buf, size_t size)
    {
        size_t r_size = size;
        char* cbuf = reinterpret_cast<char*>(buf);
        while (r_size && !m_deque.empty())
        {
            // get front buffer size
            size_t buf_size = m_deque.front().length() - m_front_pos;
            // calculate how many bytes we can put to the output buffer
            size_t cpy_size = (buf_size < r_size) ? buf_size : r_size;
            // copy data to the output buffer
            if (cbuf != nullptr)
            {
                std::memcpy(cbuf, m_deque.front().c_str() + m_front_pos, cpy_size);
                cbuf += cpy_size;
            }
            // decrease required number of bytes
            r_size -= cpy_size;
            // move tail position in the front buffer
            m_front_pos += cpy_size;
            // check if tail position reached end of the front buffer
            if (m_front_pos >= m_deque.front().length())
            {
                // remove front buffer
                m_front_pos = 0;
                m_deque.pop_front();
            }
        }
        m_cached_size -= (size - r_size);
        return (size - r_size);
    }

    // removes size bytes from the queue
    std::string pop_front(size_t size)
    {
        std::string s;

        if (size)
        {
            s.resize(size);
            size_t r = pop_front(reinterpret_cast<void*>(s.data()), size);

            if (r < size)
                s.resize(r);
        }

        return s;
    }

    // reads size bytes from the begin of the queue
    size_t read_front(void* buf, size_t size, size_t pos = 0) const
    {
        if (buf == nullptr)
            return 0;

        size_t r_size = size;
        size_t frame_pos = m_front_pos;

        auto it = m_deque.begin();
        // ищем блок в котором заканчиваются запрошенные данные
        for (; (it != m_deque.end()) && pos >= (it->length() - frame_pos); it++)
        {
            pos -= it->length() - frame_pos;
            frame_pos = 0;
        }

        char* cbuf = reinterpret_cast<char*>(buf);
        for (; r_size && (it != m_deque.end()); it++)
        {
            // get current buffer size
            size_t buf_size = it->length() - frame_pos - pos;
            // calculate how many bytes we can put to the output buffer
            size_t cpy_size = (buf_size < r_size) ? buf_size : r_size;
            // copy data to the output buffer
            std::memcpy(cbuf, it->data() + frame_pos + pos, cpy_size);
            cbuf += cpy_size;
            // decrease required number of bytes
            r_size -= cpy_size;
            // reset tail and seek positions
            frame_pos = 0;
            pos = 0;
        }
        return (size - r_size);
    }

    // reads size bytes from the queue
    std::string read_front(size_t size, size_t pos = 0) const
    {
        std::string s;

        if (size)
        {
            s.resize(size);
            size_t r = read_front(reinterpret_cast<void*>(s.data()), size, pos);

            if (r < size)
                s.resize(r);
        }

        return s;
    }

    // read a line of characters ended by \r or \n\r
    // this function does not strip the end of line characters
    bool read_line(std::string& str)
    {
        size_t pos = m_front_pos;
        size_t str_len = 0;

        for (auto it = m_deque.begin(); it != m_deque.end(); it++)
        {
            // ищем конец строки
            auto n = it->find('\n', pos);
            if (n != std::string::npos)
            {
                // окончение строки найдено

                // вычисляем позицию в которую переместится начало данных
                size_t new_front_pos = n + 1;

                // уточняем длину результирующей строки
                str_len += (n + 1 - pos);

                // резервируем место
                str.clear();
                str.reserve(str_len);

                // позиция начала копирования данных в первом блоке очереди
                size_t copy_pos = m_front_pos;
                for (auto it2 = m_deque.begin(); it2 != m_deque.end();)
                {
                    if (it2 == it)
                    {
                        // дошли до последнего блока
                        m_cached_size -= (n + 1 - copy_pos);
                        str += it2->substr(copy_pos, (n + 1 - copy_pos));

                        if (new_front_pos >= it2->length())
                        {
                            m_front_pos = 0;
                            m_deque.pop_front();
                        }
                        else
                            m_front_pos = new_front_pos;

                        // выходим из цикла конструирования строки
                        break;
                    }
                    else
                    {
                        m_cached_size -= (m_deque.front().length() - copy_pos);
                        if (copy_pos)
                        {
                            str += it2->substr(copy_pos);
                            copy_pos = 0;
                        }
                        else
                            str += *it2;
                        it2 = m_deque.erase(it2);
                    }
                }

                return true;
            }
            else
            {
                // прибавляем к длине потенциальной результирующей строки длину пройденного блока
                str_len += (it->length() - pos);
            }
            // данные в следующем блоке гарантированно начинаются с 0-го индекса
            pos = 0;
        }
        return false;
    }

    // find start of the pattern sequence
    // returns pattern position
    ssize_t find(std::string_view pattern, size_t pos = 0) const
    {
        size_t frame_pos = m_front_pos;
        size_t res_pos = 0, lres_pos = 0;

        for (auto it = m_deque.begin(); it != m_deque.end(); it++)
        {
            // проверяем попадает ли pos в регион данных блока
            if (pos >= (it->length() - frame_pos))
            {
                // нет, данный блок целиком расположен до начальной позиции поиска,
                // учитываем его логическую длину в итоговой позиции
                res_pos += it->length() - frame_pos;
                pos -= it->length() - frame_pos;
                frame_pos = 0;
                continue;
            }
            // первым делом пытаемся найти всю последовательность целиком в текущем блоке
            size_t r1 = it->find(pattern, frame_pos + pos);
            if (r1 != std::string::npos)
            {
                // найдено!
                res_pos += r1 - frame_pos;
                return static_cast<ssize_t>(res_pos);
            }
            // okay, no full match lets try to find a start of partial match
            // pattern.length() гарантировано > 0
            size_t avail_len = std::min(it->length() - frame_pos - pos, pattern.length() - 1);
            for (size_t i = it->length() - avail_len; avail_len && i < it->length(); i++, avail_len--)
            {
                const char* lpat = pattern.data();
                const char* next_check_str = it->data() + i;
                if (memcmp(next_check_str, lpat, avail_len) == 0)
                {
                    // continue matching in the next buffers
                    size_t lpat_len = pattern.length();
                    lpat += avail_len;
                    lpat_len -= avail_len;
                    lres_pos = res_pos + i - frame_pos;

                    for (auto ut = it; ++ut != m_deque.end();)
                    {
                        size_t avail_len2 = std::min(ut->length(), lpat_len);
                        next_check_str = ut->data();
                        if (std::memcmp(next_check_str, lpat, avail_len2) != 0)
                            break;
                        lpat_len -= avail_len2;
                        if (lpat_len == 0)
                            return static_cast<ssize_t>(lres_pos);
                        lpat += avail_len2;
                    }
                }
            }
            // буфер полностью пройден без совпадения — учитываем всю его
            // логическую длину (за вычетом уже потреблённых m_front_pos байт)
            res_pos += it->length() - frame_pos;
            // следующий буфер ищем с его начала
            pos = 0;
            frame_pos = 0;
        }
        return -1;
    }

private:
    // tail position in the front buffer
    size_t m_front_pos;
    // pre-calculated number of bytes in the queue
    mutable size_t m_cached_size;
    // double-ended-queue containing data buffers
    std::deque<std::string> m_deque;
};

}
#endif  /// NSSOMI_BASE_DEQUEUE_H
