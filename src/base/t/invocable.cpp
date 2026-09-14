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
#include <somi/invocable.h>

// защитник выполняет переданный код при выходе из области видимости
NSTEST(SCOPEGUARD_CLEANUP)
{
    int flag = 0;

    {
        somi::scope_guard guard([&flag]() { flag = 42; });
        NSCHECK(flag == 0);
    }

    NSCHECK(flag == 42);

    return 0;
}

// несколько защитников вызываются в порядке, обратном созданию (LIFO)
NSTEST(SCOPEGUARD_LIFO)
{
    std::string order;

    {
        somi::scope_guard first([&order]() { order += '1'; });
        somi::scope_guard second([&order]() { order += '2'; });
        somi::scope_guard third([&order]() { order += '3'; });
    }

    NSCHECK(order == "321");

    return 0;
}

// защитник выполняется даже при выброшенном исключении
NSTEST(SCOPEGUARD_WITH_EXCEPTION)
{
    int flag = 0;
    bool caught = false;

    try
    {
        somi::scope_guard guard([&flag]() { flag = 7; });
        throw std::runtime_error("boom");
    }
    catch (const std::exception&)
    {
        caught = true;
    }

    NSCHECK(caught);
    NSCHECK(flag == 7);

    return 0;
}

// защитник может быть перемещён (move construction), код выполняется только один раз
NSTEST(SCOPEGUARD_MOVE)
{
    int flag = 0;

    {
        auto makeGuard = [&flag]() { return somi::scope_guard([&flag]() { flag = 1; }); };
        auto g1 = makeGuard();
        auto g2 = std::move(g1);
    }

    NSCHECK(flag == 1);

    return 0;
}

// защитник с лямбдой, захватывающей несколько переменных и используемой в раннем выходе
NSTEST(SCOPEGUARD_EARLY_RETURN)
{
    int flag = 0;

    auto foo = [&flag]() {
        somi::scope_guard guard([&flag]() { flag = 9; });
        return -1;  // ранний выход из функции
    };

    foo();

    NSCHECK(flag == 9);

    return 0;
}

// принудительный вызов release(): cleanup выполняется сразу, деструктор больше ничего не вызывает
NSTEST(SCOPEGUARD_RELEASE)
{
    int flag = 0;

    {
        somi::scope_guard guard([&flag]() { flag = 5; });
        guard.release();
        NSCHECK(flag == 5);
    }

    // деструктор после release() не должен вызывать cleanup повторно
    NSCHECK(flag == 5);

    return 0;
}

// повторный вызов release() не выполняет cleanup ещё раз (no-op)
NSTEST(SCOPEGUARD_RELEASE_IDEMPOTENT)
{
    int flag = 0;
    int calls = 0;

    {
        somi::scope_guard guard([&calls, &flag]() {
            ++calls;
            flag += 1;
        });

        guard.release();
        guard.release();
        NSCHECK(calls == 1);
        NSCHECK(flag == 1);
    }

    NSCHECK(calls == 1);
    NSCHECK(flag == 1);

    return 0;
}