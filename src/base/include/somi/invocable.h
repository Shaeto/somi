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

#ifndef NSSOMI_INVOCABLE_H
#define NSSOMI_INVOCABLE_H

#include <concepts>
#include <optional>
#include <utility>

namespace somi
{

// Шаблон класса защитника для запуска переданного кода при своем уничтожении
template<std::invocable<> F>
class scope_guard
{
    std::optional<F> cleanup;

public:
    explicit scope_guard(F&& f) noexcept(std::is_nothrow_move_constructible_v<F>) : cleanup(std::forward<F>(f))
    {
    }

    ~scope_guard()
    {
        release();
    }

    // Принудительный вызов cleanup. После этого вызова деструктор ничего вызывать не будет.
    void release() noexcept(std::is_nothrow_invocable_v<F>)
    {
        if (cleanup)
        {
            std::invoke(*cleanup);
            cleanup.reset();
        }
    }

    scope_guard(const scope_guard&) = delete;
    scope_guard& operator=(const scope_guard&) = delete;
    scope_guard(scope_guard&&) = default;
    scope_guard& operator=(scope_guard&&) = delete;
};

// вывод типа для scope_guard
template<typename F>
scope_guard(F) -> scope_guard<F>;

}  // namespace somi

#endif  /// NSSOMI_INVOCABLE_H