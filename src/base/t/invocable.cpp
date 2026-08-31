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