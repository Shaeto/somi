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

#ifndef NSSOMI_PROPERTIES_SCALAR_H
#define NSSOMI_PROPERTIES_SCALAR_H

#include <stddef.h>
#include <ctime>
#include <functional>
#include <mutex>
#include <shared_mutex>

#include <somi/error.h>
#include <somi/concepts.h>
#include <somi/properties/error.h>

namespace somi
{

namespace props
{

class ScalarMeta
{
public:
    ScalarMeta() noexcept : update_date(0)
    {
    }

    std::time_t update_date;
    std::string updater;
};

template<typename T>
class Scalar
{
public:
    typedef T scalar_type;

public:
    virtual ~Scalar()
    {
    }

    T get() const
    {
        std::shared_lock lock(mutex_rw_);
        return item_;
    }

    OFCondition get(OptionalInvocableR<void, const T&> auto&& reader = nullptr) const
    {
        std::shared_lock lock(mutex_rw_);

        somi::tryInvoke(std::forward<decltype(reader)>(reader), item_);

        return EC_Normal;
    }

    OFCondition getMeta(OptionalInvocableR<void, const T&, const ScalarMeta&> auto&& reader = nullptr) const
    {
        std::shared_lock lock(mutex_rw_);

        somi::tryInvoke(std::forward<decltype(reader)>(reader), item_, meta_);

        return EC_Normal;
    }

    OFCondition init()
    {
        std::unique_lock lock(mutex_rw_);

        item_ = T();

        eventInit(item_, meta_);

        return EC_Normal;
    }

    OFCondition init(T item)
    {
        std::unique_lock lock(mutex_rw_);

        item_ = std::move(item);

        eventInit(item_, meta_);

        return EC_Normal;
    }

    OFCondition set(T item)
    {
        std::unique_lock lock(mutex_rw_);

        item_ = std::move(item);

        eventSet(item_, meta_);

        return EC_Normal;
    }

    OFCondition set(somi::InvocableR<bool, T&> auto&& writer)
    {
        if (somi::isNullCallable(writer))
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (std::invoke(std::forward<decltype(writer)>(writer), item_))
            eventSet(item_, meta_);

        // meta_.update_date = std::time(nullptr);
        return EC_Normal;
    }

    OFCondition update(T::value_type value_)
    {
        std::unique_lock lock(mutex_rw_);

        if constexpr (std::equality_comparable<T>)
        {
            if (item_ != value_)
            {
                item_ = T(std::move(value_));
                eventUpdate(item_, meta_);
            }
        }
        else
        {
            item_ = T(std::move(value_));
            eventUpdate(item_, meta_);
        }
        return EC_Normal;
    }

    OFCondition update(T item)
    {
        std::unique_lock lock(mutex_rw_);

        if constexpr (std::equality_comparable<T>)
        {
            if (item_ != item)
            {
                item_ = std::move(item);
                eventUpdate(item_, meta_);
            }
        }
        else
        {
            item_ = std::move(item);
            eventUpdate(item_, meta_);
        }
        return EC_Normal;
    }

    OFCondition update(somi::InvocableR<bool, T&> auto&& updater)
    {
        if (somi::isNullCallable(updater))
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (std::invoke(std::forward<decltype(updater)>(updater), item_))
            eventUpdate(item_, meta_);

        return EC_Normal;
    }

    OFCondition initMeta(somi::InvocableR<void, T&, ScalarMeta&> auto&& writer)
    {
        if (somi::isNullCallable(writer))
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        std::invoke(std::forward<decltype(writer)>(writer), item_, meta_);

        eventInit(item_, meta_);

        return EC_Normal;
    }

    OFCondition setMeta(somi::InvocableR<void, T&, ScalarMeta&> auto&& writer)
    {
        if (somi::isNullCallable(writer))
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        std::invoke(std::forward<decltype(writer)>(writer), item_, meta_);

        eventSet(item_, meta_);

        return EC_Normal;
    }

protected:
    virtual void eventSet(const T&, const ScalarMeta&)
    {
    }

    virtual void eventUpdate(const T&, const ScalarMeta&)
    {
    }

    virtual void eventInit(const T&, const ScalarMeta&)
    {
    }

private:
    T item_;
    ScalarMeta meta_;
    mutable std::shared_mutex mutex_rw_;
};

}
}
#endif  // NSSOMI_PROPERTIES_TABLE_H