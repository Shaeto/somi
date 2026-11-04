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

#ifndef NSSOMI_PROPERTIES_ENTITY_H
#define NSSOMI_PROPERTIES_ENTITY_H

#include <queue>
#include <list>
#include <tuple>
#include <mutex>
#include <atomic>

#include <somi/properties/table.h>
#include <somi/properties/scalar.h>

namespace somi
{

namespace props
{

template<class T>
class TableEntity : public T
{
public:
    enum class EventType
    {
        kAny,
        kLoad,
        kAdd,
        kSet,
        kUpdate,
        kRemove
    };

public:
    TableEntity() : T(), has_any_handler_(false)
    {
    }

public:
    using Handler = std::function<void(EventType,
        const typename T::index_type&,
        const typename T::entry_type&,
        const typename T::entry_type::ChangeMask&,
        const EntryMeta&)>;

    void addEventListener(EventType et, std::string listener_id, Handler handler)
    {
        std::lock_guard lock(mutex_l_);
        handlers_.emplace_back(et, std::move(listener_id), std::move(handler));
        has_any_handler_.store(true, std::memory_order_relaxed);
    }

    void removeEventListener(EventType et, const std::string& listener_id)
    {
        std::lock_guard lock(mutex_l_);
        for (auto it = handlers_.begin(); it != handlers_.end();)
        {
            if ((et == EventType::kAny || std::get<0>(*it) == et) && (std::get<1>(*it) == listener_id))
            {
                it = handlers_.erase(it);
            }
            else
                it++;
        }
        has_any_handler_.store(handlers_.size() != 0, std::memory_order_relaxed);
    }

    void dispatchEvents()
    {
        while (1)
        {
            mutex_e_.lock();
            if (events_.size() == 0)
            {
                mutex_e_.unlock();
                break;
            }
            auto e = std::move(events_.front());
            events_.pop();
            mutex_e_.unlock();

            std::lock_guard lock(mutex_l_);
            for (const auto& f : handlers_)
            {
                if (std::get<0>(f) == EventType::kAny || std::get<0>(f) == std::get<0>(e))
                {
                    std::get<2>(f)(std::get<0>(e), std::get<1>(e), std::get<2>(e), std::get<3>(e), std::get<4>(e));
                }
            }
        }
    }

protected:
    void eventLoad(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventLoad(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kLoad, index, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventAdd(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventAdd(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kAdd, index, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventSet(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventSet(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kSet, index, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventUpdate(const typename T::index_type& index,
        const typename T::entry_type& entry,
        const typename T::entry_type::ChangeMask& change_mask,
        const EntryMeta& entry_meta) override
    {
        T::eventUpdate(index, entry, change_mask, entry_meta);
        if (change_mask.none())
            return;
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kUpdate, index, entry, change_mask, entry_meta);
    }

    void eventRemove(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventRemove(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kRemove, index, entry, T::entry_type::all_fields_mask, entry_meta);
    }

private:
    std::mutex mutex_l_;
    std::mutex mutex_e_;
    std::list<std::tuple<const EventType, const std::string, const Handler>> handlers_;
    std::queue<std::tuple<const EventType,
        const typename T::index_type,
        const typename T::entry_type,
        const typename T::entry_type::ChangeMask,
        const EntryMeta>>
        events_;

    std::atomic<bool> has_any_handler_;
};

template<class T>
class ScalarEntity : public T
{
public:
    enum class EventType
    {
        kAny,
        kInit,
        kSet,
        kUpdate
    };

public:
    ScalarEntity() : has_any_handler_(false)
    {
    }

public:
    using Handler = std::function<void(EventType, const typename T::scalar_type&, const ScalarMeta&)>;

    void addEventListener(EventType et, std::string listener_id, Handler handler)
    {
        std::lock_guard lock(mutex_l_);
        handlers_.emplace_back(et, std::move(listener_id), std::move(handler));
        has_any_handler_.store(true, std::memory_order_relaxed);
    }

    void removeEventListener(EventType et, std::string listenerId)
    {
        std::lock_guard lock(mutex_l_);
        for (auto it = handlers_.begin(); it != handlers_.end();)
        {
            if ((et == EventType::kAny || std::get<0>(*it) == et) && (std::get<1>(*it) == listenerId))
            {
                it = handlers_.erase(it);
            }
            else
                it++;
        }
        has_any_handler_.store(handlers_.size() != 0, std::memory_order_relaxed);
    }

    void dispatchEvents()
    {
        while (1)
        {
            mutex_e_.lock();
            if (events_.size() == 0)
            {
                mutex_e_.unlock();
                break;
            }
            auto e = std::move(events_.front());
            events_.pop();
            mutex_e_.unlock();

            std::lock_guard lock(mutex_l_);
            for (const auto& f : handlers_)
            {
                if (std::get<0>(f) == EventType::kAny || std::get<0>(f) == std::get<0>(e))
                {
                    std::get<2>(f)(std::get<0>(e), std::get<1>(e), std::get<2>(e));
                }
            }
        }
    }

protected:
    void eventSet(const typename T::scalar_type& scalar, const ScalarMeta& scalar_meta) override
    {
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kSet, scalar, scalar_meta);
    }

    void eventUpdate(const typename T::scalar_type& scalar, const ScalarMeta& scalar_meta) override
    {
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kUpdate, scalar, scalar_meta);
    }

    void eventInit(const typename T::scalar_type& scalar, const ScalarMeta& scalar_meta) override
    {
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        events_.emplace(EventType::kInit, scalar, scalar_meta);
    }

private:
    // для работы со списком слушателей
    std::mutex mutex_l_;
    // для обработки событий
    std::mutex mutex_e_;
    std::list<std::tuple<EventType, std::string, const Handler>> handlers_;
    std::queue<std::tuple<EventType, typename T::scalar_type, const ScalarMeta>> events_;

    std::atomic<bool> has_any_handler_;
};

}
}
#endif  // NSSOMI_PROPERTIES_ENTITY_H