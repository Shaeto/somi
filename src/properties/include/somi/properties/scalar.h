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

    OFCondition get(const std::function<void(const T&)>& reader) const
    {
        std::shared_lock lock(mutex_rw_);

        if (reader)
            reader(item_);

        return EC_Normal;
    }

    OFCondition getMeta(const std::function<void(const T&, const ScalarMeta&)>& reader) const
    {
        std::shared_lock lock(mutex_rw_);

        if (reader)
            reader(item_, meta_);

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

    OFCondition set(const std::function<bool(T&)>& writer)
    {
        if (writer == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (writer(item_))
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

    OFCondition update(const std::function<bool(T&)>& updater)
    {
        if (updater == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (updater(item_))
            eventUpdate(item_, meta_);

        return EC_Normal;
    }

    OFCondition initMeta(const std::function<void(T&, ScalarMeta& m)>& writer)
    {
        if (writer == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        writer(item_, meta_);

        eventInit(item_, meta_);

        return EC_Normal;
    }

    OFCondition setMeta(const std::function<void(T&, ScalarMeta& m)>& writer)
    {
        if (writer == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        writer(item_, meta_);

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