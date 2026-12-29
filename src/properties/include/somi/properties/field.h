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

#ifndef NSSOMI_PROPERTIES_FIELD_H
#define NSSOMI_PROPERTIES_FIELD_H

#include <bitset>
#include <utility>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace somi
{

namespace props
{

// шаблон описание поля
template<typename Owner, auto MemberPtr, size_t Idx>
struct FieldDescriptor
{
    using owner_type = Owner;
    static constexpr auto member_ptr = MemberPtr;
    static constexpr size_t index = Idx;
};

template<typename... Descriptors>
struct FieldList
{
};

// установка нового значения поля и признака изменения поля в  записи
template<typename Owner, auto MemberPtr, size_t Idx, typename Obj, typename U>
    requires std::is_same_v<std::remove_cvref_t<Obj>, Owner> && (Idx < Obj::FieldIndex::count)
constexpr void set_and_track(FieldDescriptor<Owner, MemberPtr, Idx>, Obj& obj, U&& new_value, typename Obj::ChangeMask& mask)
{
    auto& field = obj.*MemberPtr;
    if (field != new_value)
    {
        field = std::forward<U>(new_value);
        mask.set(Idx);
    }
}

// добавление дельты к значению поля и установка признака изменения поля записи
template<typename Owner, auto MemberPtr, size_t Idx, typename Obj, typename U>
    requires std::is_same_v<std::remove_cvref_t<Obj>, Owner> && (Idx < Obj::FieldIndex::count)
constexpr void add_and_track(FieldDescriptor<Owner, MemberPtr, Idx>, Obj& obj, U&& add_value, typename Obj::ChangeMask& mask)
{
    auto& field = obj.*MemberPtr;
    if (add_value)
    {
        field += std::forward<U>(add_value);
        mask.set(Idx);
    }
}

// Вспомогательная шаблонная функция для одного поля
template<typename Desc, typename DestObj, typename SrcObj>
constexpr void update_single_field(DestObj& dest, SrcObj&& src, const typename DestObj::ChangeMask& src_mask)
{
    if (src_mask.test(Desc::index))
    {
        if constexpr (std::is_rvalue_reference_v<SrcObj&&>)
        {
            dest.*(Desc::member_ptr) = std::move(src.*(Desc::member_ptr));
        }
        else
        {
            dest.*(Desc::member_ptr) = src.*(Desc::member_ptr);
        }
    }
}

// внутренний шаблон реализации update
template<typename DestObj, typename SrcObj, typename... Descriptors>
constexpr void update_impl(DestObj& dest,
    typename DestObj::ChangeMask& dest_mask,
    SrcObj&& src,
    const typename DestObj::ChangeMask& src_mask,
    FieldList<Descriptors...>)
{
    if (src_mask.none())
    {
        return;
    }

    // Плоский fold expression без вложенных замыканий
    (update_single_field<Descriptors>(dest, std::forward<SrcObj>(src), src_mask), ...);

    dest_mask |= src_mask;
}

// переносит или копирует из src все поля отмеченные в change_mask в dest
template<typename DestObj, typename SrcObj>
    requires std::is_same_v<DestObj, std::remove_cvref_t<SrcObj>>
constexpr void update(
    DestObj& dest, typename DestObj::ChangeMask& dest_mask, SrcObj&& src, const typename DestObj::ChangeMask& src_mask)
{
    update_impl(dest, dest_mask, std::forward<SrcObj>(src), src_mask, typename DestObj::Fields::All{});
}

}  // namespace props

}  // namespace somi

#endif  // NSSOMI_PROPERTIES_FIELD_H
