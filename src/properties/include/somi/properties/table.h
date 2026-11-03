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

#ifndef NSSOMI_PROPERTIES_TABLE_H
#define NSSOMI_PROPERTIES_TABLE_H

#include <stddef.h>
#include <ctime>
#include <functional>
#include <mutex>
#include <memory>
#include <shared_mutex>
#include <unordered_map>

#include <somi/error.h>
#include <somi/properties/error.h>
#include <somi/properties/entry.h>
#include <somi/properties/index.h>

#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace props
{

template<typename T, typename I>
class Table;

template<typename T, typename I>
class Table
{
public:
    typedef I index_type;
    typedef T entry_type;

public:
    Table()
    {
    }

    virtual ~Table()
    {
    }

    const I& get_cur_index() const
    {
        return index_;
    }

    void set_cur_index(I index)
    {
        index_ = index;
    }

    OFCondition get(const I& index, const std::function<void(const I&, const T&)>& reader) const
    {
        std::shared_lock lock(mutex_rw_);

        const auto& r = items_.find(index);

        if (r == items_.end())
            return makeOFCondition(OFM_somiprops,
                EPropCond_EntryNotFound,
                OF_error,
                (std::string("Entry index ") + std::string(index) + " not found").c_str());

        if (reader)
            reader(index, r->second.first);

        return EC_Normal;
    }

    OFCondition getMeta(const I& index, const std::function<void(const I&, const T&, const EntryMeta&)>& reader) const
    {
        std::shared_lock lock(mutex_rw_);

        const auto& r = items_.find(index);

        if (r == items_.end())
            return makeOFCondition(OFM_somiprops,
                EPropCond_EntryNotFound,
                OF_error,
                (std::string("Entry index ") + std::string(index) + " not found").c_str());

        if (reader)
            reader(index, r->second.first, r->second.second);

        return EC_Normal;
    }

    size_t getEach(const std::function<bool(const I&, const T&)>& reader) const
    {
        if (reader == nullptr)
            return items_.size();

        std::shared_lock lock(mutex_rw_);

        return getEach_nolock(reader);
    }

    size_t getEachMeta(const std::function<bool(const I&, const T&, const EntryMeta&)>& reader) const
    {
        if (reader == nullptr)
            return items_.size();

        std::shared_lock lock(mutex_rw_);

        size_t num = 0;

        for (const auto& [key, value] : items_)
        {
            num++;

            if (!reader(key, value.first, value.second))
                break;
        }

        return num;
    }

    OFCondition load(const I& index, const std::function<void(const I&, T&, EntryMeta&)>& loader)
    {
        if (loader == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (items_.size())
        {
            if (items_.find(index) != items_.end())
                return makeOFCondition(OFM_somiprops,
                    EPropCond_EntryNotFound,
                    OF_error,
                    ("The entry index " + std::string(index) + " already exists").c_str());
        }

        T r;
        EntryMeta m;

        loader(index, r, m);

        OFCondition cond = validate(index, r);
        if (cond.bad())
            return cond;

        cond = init(r);
        if (cond.bad())
            return cond;

        items_[index] = { r, m };

        eventLoad(index, r, m);

        return EC_Normal;
    }

    OFCondition add(const std::function<OFCondition(const I&, T&, std::string&)>& adder)
    {
        if (adder == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        I index = index_.next();

        if (items_.size())
        {
            if (items_.find(index) != items_.end())
                return makeOFCondition(OFM_somiprops,
                    EPropCond_EntryNotFound,
                    OF_error,
                    ("The entry index " + std::string(index) + " already exists").c_str());
        }

        T r;
        EntryMeta m;

        OFCondition cond = adder(index, r, m.creator);
        if (cond.bad())
            return cond;

        cond = validate(index, r);
        if (cond.bad())
            return cond;

        cond = init(r);
        if (cond.bad())
            return cond;

        m.create_date = std::time(nullptr);
        items_[index] = { r, m };

        eventAdd(index, r, m);

        return EC_Normal;
    }

    OFCondition add(const I& index, const std::function<OFCondition(const I&, T&, EntryMeta&)>& adder)
    {
        if (adder == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        if (items_.size())
        {
            if (items_.find(index) != items_.end())
                return makeOFCondition(OFM_somiprops,
                    EPropCond_EntryNotFound,
                    OF_error,
                    ("The entry index " + std::string(index) + " already exists").c_str());
        }

        T r;
        EntryMeta m;

        OFCondition cond = adder(index, r, m);
        if (cond.bad())
            return cond;

        cond = validate(index, r);
        if (cond.bad())
            return cond;

        cond = init(r);
        if (cond.bad())
            return cond;

        items_[index] = { r, m };

        eventAdd(index, r, m);

        return EC_Normal;
    }

    OFCondition set(const I& index, const std::function<OFCondition(const I&, T&, std::string&)>& writer)
    {
        if (writer == nullptr)
            return EC_IllegalParameter;

        std::unique_lock lock(mutex_rw_);

        auto it = items_.find(index);

        if (it == items_.end())
            return makeOFCondition(OFM_somiprops,
                EPropCond_EntryNotFound,
                OF_error,
                (std::string("Entry index ") + std::string(index) + " not found").c_str());

        T& r = it->second.first;
        EntryMeta& m = it->second.second;

        OFCondition cond = writer(index, r, m.updater);
        if (cond.bad())
            return cond;

        cond = validate(index, r);
        if (cond.bad())
            return cond;

        it->second.second.update_date = std::time(nullptr);

        eventSet(index, r, m);

        return EC_Normal;
    }

    OFCondition update(const I& index, const std::function<bool(const I&, T&, typename T::ChangeMask&)>& updater)
    {
        if (updater == nullptr)
            return EC_IllegalParameter;

        /// std::shared_lock lock(mutex_rw_);
        std::unique_lock lock(mutex_rw_);

        const auto& r = items_.find(index);

        if (r == items_.end())
            return makeOFCondition(OFM_somiprops,
                EPropCond_EntryNotFound,
                OF_error,
                (std::string("Entry index ") + std::string(index) + " not found").c_str());

        /// std::lock_guard lock2(mutex_u_);

        const EntryMeta& m = r->second.second;
        typename T::ChangeMask change_mask;

        if (updater(index, r->second.first, change_mask))
            eventUpdate(index, r->second.first, change_mask, m);

        return EC_Normal;
    }

    size_t updateEach(const std::function<bool(const I&, T&, typename T::ChangeMask&)>& updater)
    {
        if (updater == nullptr)
            return 0;

        /// std::shared_lock lock(mutex_rw_);
        std::unique_lock lock(mutex_rw_);

        size_t num = 0;

        for (auto it = items_.begin(); it != items_.end(); it++)
        {
            /// std::lock_guard lock2(mutex_u_);

            typename T::ChangeMask change_mask;
            if (updater(it->first, it->second.first, change_mask))
            {
                const EntryMeta& m = it->second.second;
                eventUpdate(it->first, it->second.first, change_mask, m);
                num++;
            }
        }

        return num;
    }

    OFCondition remove(const I& index, const std::function<void(const I&, const T&)>& reader)
    {
        std::unique_lock lock(mutex_rw_);

        auto it = items_.find(index);

        if (it == items_.end())
            return makeOFCondition(OFM_somiprops,
                EPropCond_EntryNotFound,
                OF_error,
                (std::string("Entry index ") + std::string(index) + " not found").c_str());

        if (reader)
            reader(index, it->second.first);

        const EntryMeta& m = it->second.second;

        eventRemove(index, it->second.first, m);

        items_.erase(it);

        return EC_Normal;
    }

    size_t removeEach(const std::function<bool(const I&, const T&)>& condition)
    {
        if (condition == nullptr)
            return 0;

        std::unique_lock lock(mutex_rw_);

        size_t num = 0;

        for (auto it = items_.begin(); it != items_.end();)
        {
            if (!condition(it->first, it->second.first))
            {
                it++;
                continue;
            }

            const EntryMeta& m = it->second.second;

            eventRemove(it->first, it->second.first, m);

            it = items_.erase(it);
            num++;
        }

        return num;
    }

    size_t removeAll()
    {
        return removeEach(
            [](const I&, const T&) -> bool
            {
                return true;
            });
    }

    size_t size() const
    {
        std::shared_lock lock(mutex_rw_);

        return items_.size();
    }

    // опциональный метод создание вычисляемых полей записи, автоматически не вызывается
    // метод предназначен для использования на этапе подготовки данных
    // например в adder
    virtual OFCondition create([[maybe_unused]] T& entry) const
    {
        return EC_Normal;
    }

protected:
    virtual void eventLoad(const I&, const T&, const EntryMeta&)
    {
    }

    virtual void eventAdd(const I&, const T&, const EntryMeta&)
    {
    }

    virtual void eventSet(const I&, const T&, const EntryMeta&)
    {
    }

    virtual void eventUpdate(const I&, const T&, const T::ChangeMask&, const EntryMeta&)
    {
    }

    virtual void eventRemove(const I&, const T&, const EntryMeta&)
    {
    }

    /// инициализация полей записи (уникальный идентификаторы и тп) после успешного прохождения проверки через validate()
    virtual OFCondition init([[maybe_unused]] T& entry)
    {
        return EC_Normal;
    }

    virtual OFCondition validate([[maybe_unused]] const I& index, [[maybe_unused]] const T& entry)
    {
        return EC_Normal;
    }

    size_t getEach_nolock(const std::function<bool(const I&, const T&)>& reader) const
    {
        if (reader == nullptr)
            return items_.size();

        size_t num = 0;

        for (const auto& [key, value] : items_)
        {
            num++;

            if (!reader(key, value.first))
                break;
        }

        return num;
    }

private:
    std::unordered_map<I, std::pair<T, EntryMeta>> items_;
    I index_;
    mutable std::shared_mutex mutex_rw_;
    /// std::mutex mutex_u_;
};

}
}
#endif  // NSSOMI_PROPERTIES_TABLE_H