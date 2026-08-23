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

    OFCondition set()
    {
        std::unique_lock lock(mutex_rw_);

        item_ = T();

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

    OFCondition update(T item)
    {
        std::unique_lock lock(mutex_rw_);

        item_ = std::move(item);

        eventUpdate(item_, meta_);

        return EC_Normal;
    }

    OFCondition update(const std::function<bool(T&)>& updater)
    {
        if (updater == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (writer(item_))
            eventUpdate(item_, meta_);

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