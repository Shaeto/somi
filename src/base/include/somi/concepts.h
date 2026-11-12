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

#ifndef NSSOMI_CONCEPTS_H
#define NSSOMI_CONCEPTS_H

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace somi
{

// Концепт: вызываемый объект с проверкой возвращаемого типа Ret
template<typename F, typename Ret, typename... Args>
concept InvocableR
    = std::invocable<F, Args...> && (std::is_void_v<Ret> || std::convertible_to<std::invoke_result_t<F, Args...>, Ret>);

// Концепт: опциональный вызываемый объект (допускает nullptr)
template<typename F, typename Ret, typename... Args>
concept OptionalInvocableR = std::is_null_pointer_v<std::decay_t<F>> || InvocableR<F, Ret, Args...>;

// Проверка на пустоту на этапе компиляции или в рантайме
template<typename F>
constexpr bool isNullCallable(const F& fn) noexcept
{
    if constexpr (std::is_null_pointer_v<std::decay_t<F>>)
    {
        return true;
    }
    else if constexpr (requires { static_cast<bool>(fn == nullptr); })
    {
        return fn == nullptr;
    }
    else
    {
        return false;
    }
}

// Безопасный вызов опционального коллбэка (для функций, возвращающих void)
template<typename F, typename... Args>
    requires(std::is_null_pointer_v<std::decay_t<F>> || std::invocable<F, Args...>)
constexpr void tryInvoke(F&& fn, Args&&... args) noexcept(
    std::is_null_pointer_v<std::decay_t<F>> || std::is_nothrow_invocable_v<F, Args...>)
{
    if constexpr (std::invocable<F, Args...>)
    {
        if (!isNullCallable(fn))
            std::invoke(std::forward<F>(fn), std::forward<Args>(args)...);
    }
}

// Перегрузка для коллбэков, возвращающих значение (возвращает std::optional<Ret>)
template<typename F, typename... Args>
    requires std::invocable<F, Args...> && (!std::is_void_v<std::invoke_result_t<F, Args...>>)
constexpr auto tryInvokeResult(F&& fn, Args&&... args) noexcept(std::is_nothrow_invocable_v<F, Args...>)
    -> std::optional<std::invoke_result_t<F, Args...>>
{
    if (isNullCallable(fn))
        return std::nullopt;

    return std::invoke(std::forward<F>(fn), std::forward<Args>(args)...);
}

// Перегрузка tryInvokeResult для литерала nullptr
template<typename Ret, typename... Args>
constexpr std::optional<Ret> tryInvokeResult(std::nullptr_t, Args&&...) noexcept
{
    return std::nullopt;
}

}  // namespace somi

#endif  // NSSOMI_CONCEPTS_H