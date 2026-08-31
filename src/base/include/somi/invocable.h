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