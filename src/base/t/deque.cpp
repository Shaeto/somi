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

#include <somi/tests/test.h>
#include <somi/deque.h>
#include <cstring>
#include <string>

// тестирование класса somi::dequeue
// buffered double ended queue

static std::string make_data(size_t count)
{
    std::string s;
    s.reserve(count);
    for (size_t i = 0; i < count; i++)
        s.push_back(static_cast<char>('a' + (i % 26)));
    return s;
}

NSTEST(DequeueBasic)
{
    {
        somi::dequeue dq;

        NSCHECK(dq.empty());
        NSCHECK(dq.size() == 0);
        NSCHECK(dq.to_string().empty());
    }

    // push_back(const void*, size) и пустой push не меняют состояние
    {
        somi::dequeue dq;
        const char* data = "hello";

        NSCHECK(dq.empty());
        dq.push_back(nullptr, 0);
        NSCHECK(dq.empty());

        dq.push_back(data, 0);
        NSCHECK(dq.empty());

        dq.push_back(data, 5);
        NSCHECK(!dq.empty());
        NSCHECK(dq.size() == 5);
        NSCHECK(dq.to_string() == "hello");
        NSCHECK(dq.empty());
        NSCHECK(dq.size() == 0);
    }

    // push_back(const std::string&)
    {
        somi::dequeue dq;
        std::string a = "abc";
        std::string b = "def";

        dq.push_back(a);
        dq.push_back(b);
        NSCHECK(dq.size() == 6);
        NSCHECK(dq.to_string() == "abcdef");
    }

    // push_back(std::string&&) с пустой строкой
    {
        somi::dequeue dq;
        dq.push_back(std::string(""));
        NSCHECK(dq.empty());

        dq.push_back(std::string("xyz"));
        NSCHECK(dq.size() == 3);
        NSCHECK(dq.to_string() == "xyz");
    }

    return 0;
}

NSTEST(DequeueClear)
{
    {
        somi::dequeue dq;

        dq.push_back("abcd", 4);
        dq.push_back(std::string("ef"));
        NSCHECK(dq.size() == 6);

        dq.clear();
        NSCHECK(dq.empty());
        NSCHECK(dq.size() == 0);
        NSCHECK(dq.to_string().empty());
    }

    return 0;
}

NSTEST(DequeuePopFront)
{
    // pop_front(void*, size) частями, частичный pop
    {
        somi::dequeue dq;
        dq.push_back("hello", 5);
        dq.push_back(" world", 6);

        char buf[64];
        memset(buf, 0, sizeof(buf));

        // вытянуть 3 байта
        size_t r = dq.pop_front(buf, 3);
        NSCHECK(r == 3);
        NSCHECK(std::string(buf, 3) == "hel");
        NSCHECK(dq.size() == 8);

        // вытянуть больше чем есть
        r = dq.pop_front(buf, 100);
        NSCHECK(r == 8);
        NSCHECK(std::string(buf, 8) == "lo world");
        NSCHECK(dq.size() == 0);
        NSCHECK(dq.empty());

        // из пустой очереди
        r = dq.pop_front(buf, 10);
        NSCHECK(r == 0);
    }

    // pop_front(size) возвращает строку
    {
        somi::dequeue dq;
        dq.push_back("0123456789", 10);

        NSCHECK(dq.pop_front(3) == "012");
        NSCHECK(dq.pop_front(3) == "345");
        NSCHECK(dq.pop_front(100) == "6789");
        NSCHECK(dq.empty());
    }

    // pop_front(size) когда запрошено больше, чем есть
    {
        somi::dequeue dq;
        dq.push_back("ab", 2);
        NSCHECK(dq.pop_front(5) == "ab");
        NSCHECK(dq.empty());
    }

    // pop_front(void* = nullptr) позволяет просто отбросить данные
    {
        somi::dequeue dq;
        dq.push_back("abc", 3);
        dq.push_back("def", 3);
        NSCHECK(dq.pop_front(nullptr, 4) == 4);
        NSCHECK(dq.size() == 2);
        NSCHECK(dq.to_string() == "ef");
    }

    return 0;
}

NSTEST(DequeueReadFront)
{
    // read_front не удаляет данные из очереди
    {
        somi::dequeue dq;
        dq.push_back("abcdef", 6);
        dq.push_back("ghij", 4);

        NSCHECK(dq.read_front(5) == "abcde");
        NSCHECK(dq.size() == 10);

        NSCHECK(dq.read_front(10) == "abcdefghij");
        NSCHECK(dq.size() == 10);

        // чтение за пределами данных
        NSCHECK(dq.read_front(100) == "abcdefghij");
        NSCHECK(dq.size() == 10);

        // исходные данные не тронуты
        NSCHECK(dq.to_string() == "abcdefghij");
        NSCHECK(dq.empty());
    }

    // read_front(void*, size, pos) чтение с позиции внутри одной буферной зоны
    {
        somi::dequeue dq;
        dq.push_back("0123456789", 10);

        char buf[16];
        memset(buf, 0, sizeof(buf));
        NSCHECK(dq.read_front(buf, 4, 3) == 4);
        NSCHECK(std::string(buf, 4) == "3456");

        // чтение с pos == size должно вернуть 0
        NSCHECK(dq.read_front(buf, 4, 10) == 0);

        // чтение с pos больше size
        NSCHECK(dq.read_front(buf, 4, 100) == 0);
    }

    // read_front с pos, пересекающим границу буферов
    {
        somi::dequeue dq;
        dq.push_back("abc", 3);  // фрагмент 1
        dq.push_back("def", 3);  // фрагмент 2
        dq.push_back("ghi", 3);  // фрагмент 3

        // после pop_front позиция m_front_pos внутри первого фрагмента
        NSCHECK(dq.pop_front(1) == "a");
        // логические данные теперь: "bcdefghi"

        // читаем с pos=1 абсолютной ("cdefgh")
        NSCHECK(dq.read_front(6, 1) == "cdefgh");

        // pos, попадающий во второй фрагмент (абс. 4 = "fgh")
        NSCHECK(dq.read_front(3, 4) == "fgh");
    }

    return 0;
}

NSTEST(DequeueToSstring)
{
    {
        somi::dequeue dq;
        dq.push_back("one", 3);
        dq.push_back("two", 3);
        dq.push_back("three", 5);

        NSCHECK(dq.size() == 11);
        NSCHECK(dq.to_string() == "onetwothree");
        NSCHECK(dq.empty());
        NSCHECK(dq.size() == 0);
    }

    return 0;
}

NSTEST(DequeueReadLine)
{
    // строка в одном фрагменте, заканчивается \n
    {
        somi::dequeue dq;
        dq.push_back("first\n", 6);
        dq.push_back("second\n", 7);

        std::string line;
        NSCHECK(dq.read_line(line));
        NSCHECK(line == "first\n");
        NSCHECK(dq.size() == 7);

        NSCHECK(dq.read_line(line));
        NSCHECK(line == "second\n");
        NSCHECK(dq.empty());

        // строк больше нет
        NSCHECK(!dq.read_line(line));
    }

    // строка, пересекающая границу фрагментов
    {
        somi::dequeue dq;
        dq.push_back("ab", 2);
        dq.push_back("cd\n", 3);
        dq.push_back("efgh", 4);

        std::string line;
        NSCHECK(dq.read_line(line));
        NSCHECK(line == "abcd\n");
        NSCHECK(dq.size() == 4);

        // нет \n в оставшихся данных
        NSCHECK(!dq.read_line(line));
        NSCHECK(dq.size() == 4);
    }

    // несколько фрагментов до строки
    {
        somi::dequeue dq;
        dq.push_back("aaaa", 4);
        dq.push_back("bbbb", 4);
        dq.push_back("cc\n", 3);
        dq.push_back("dd", 2);

        std::string line;
        NSCHECK(dq.read_line(line));
        NSCHECK(line == "aaaabbbbcc\n");
        NSCHECK(dq.size() == 2);
        NSCHECK(dq.to_string() == "dd");
    }

    // \r\n окончание
    {
        somi::dequeue dq;
        dq.push_back("line\r\n", 6);
        dq.push_back("tail", 4);

        std::string line;
        NSCHECK(dq.read_line(line));
        NSCHECK(line == "line\r\n");
        NSCHECK(dq.size() == 4);
    }

    // \n в самом начале (первый байт)
    {
        somi::dequeue dq;
        dq.push_back("\nab", 3);

        std::string line;
        NSCHECK(dq.read_line(line));
        NSCHECK(line == "\n");
        NSCHECK(dq.size() == 2);
        NSCHECK(dq.to_string() == "ab");
    }

    return 0;
}

NSTEST(DequeueFind)
{
    // поиск в одном фрагменте
    {
        somi::dequeue dq;
        dq.push_back("hello world", 11);
        NSCHECK(dq.find("world") == 6);
        NSCHECK(dq.find("hello") == 0);
        NSCHECK(dq.find("nope") == -1);

        // с позиции (для pos-аргумента используем std::string, иначе
        // строковый литерал привязывается к перегрузке find(const char*, size_t pat_len)
        // и число интерпретируется как длина паттерна, а не как позиция)
        NSCHECK(dq.find("o", 4) == 4);
        NSCHECK(dq.find("o", 5) == 7);
        NSCHECK(dq.find("l", 3) == 3);
    }

    // паттерн, пересекающий границу фрагментов (pos = 0)
    {
        somi::dequeue dq;
        dq.push_back("abc", 3);
        dq.push_back("def", 3);
        dq.push_back("ghi", 3);

        // "cdef" пересекает границу
        NSCHECK(dq.find("cdef") == 2);
        // "defgh" пересекает границу
        NSCHECK(dq.find("defgh") == 3);
        // полный "abcdefgh"
        NSCHECK(dq.find("abcdefgh") == 0);
        // не найден
        NSCHECK(dq.find("zzz") == -1);
    }

    // поиск после pop_front (m_front_pos != 0)
    {
        somi::dequeue dq;
        dq.push_back("0123456789", 10);
        dq.pop_front(2);  // логические данные: "23456789"

        NSCHECK(dq.find("23") == 0);
        NSCHECK(dq.find("456") == 2);
        NSCHECK(dq.find("012") == -1);
    }

    // поиск с pos, пересекающим границу фрагментов
    {
        somi::dequeue dq;
        dq.push_back("abc", 3);
        dq.push_back("def", 3);
        dq.push_back("ghi", 3);
        // логические данные: "abcdefghi"

        // pos указывает внутрь первого фрагмента
        NSCHECK(dq.find("bcde", 1) == 1);
        // pos пересекает границу, паттерн целиком во втором фрагменте
        NSCHECK(dq.find("fgh", 5) == 5);
        // pos в последнем фрагменте
        NSCHECK(dq.find("ghi", 6) == 6);
    }

    return 0;
}

NSTEST(DequeueMixed)
{
    // смешанная последовательность операций, проверка целостности данных
    {
        somi::dequeue dq;

        dq.push_back("a", 1);
        dq.push_back("bcd", 3);
        NSCHECK(dq.pop_front(2) == "ab");

        dq.push_back("efgh", 4);
        NSCHECK(dq.size() == 6);

        // read_front ничего не меняет
        NSCHECK(dq.read_front(6) == "cdefgh");
        NSCHECK(dq.size() == 6);

        // find работает на оставшихся данных
        NSCHECK(dq.find("efg") == 2);

        NSCHECK(dq.to_string() == "cdefgh");
        NSCHECK(dq.empty());
    }

    // большой объём данных, разбитый на много фрагментов
    {
        somi::dequeue dq;
        std::string expected;
        for (unsigned int i = 0; i < 100; i++)
        {
            std::string part = make_data(i + 1);
            expected += part;
            dq.push_back(part);
        }

        NSCHECK(dq.size() == expected.size());
        NSCHECK(dq.to_string() == expected);
        NSCHECK(dq.empty());
    }

    return 0;
}