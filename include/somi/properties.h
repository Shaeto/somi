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

#ifndef NSSOMI_PROPERTIES_HELPER_CLASSES_H
#define NSSOMI_PROPERTIES_HELPER_CLASSES_H

#include <utility>
#include <memory>
#include <mutex>
#include <vector>
#include <functional>
#include <unordered_set>
#include <optional>

#include <somi/concepts.h>

namespace somi
{

// класс обеспечивающий автоматическое создание и удаление временной записи в таблице
template<class T>
class EphemeralTableEntry
{
public:
    EphemeralTableEntry(T& table, std::function<void(typename T::entry_type&)> fEntry) : m_table(table), m_index()
    {
        m_table.add(
            [this, fEntry = std::move(fEntry)](const auto& index, auto& entry, std::string& creator) -> OFCondition
            {
                m_index = index;
                creator = "---";
                if (fEntry)
                    fEntry(entry);
                return EC_Normal;
            });
    }

    EphemeralTableEntry(EphemeralTableEntry&& that) noexcept : m_table(that.m_table), m_index(std::move(that.m_index))
    {
    }

    EphemeralTableEntry(const EphemeralTableEntry&) = delete;

    virtual ~EphemeralTableEntry()
    {
        if (m_index.has_value())
        {
            m_table.remove(m_index.value(), nullptr);
        }
    }

    const std::optional<typename T::index_type>& index() const
    {
        return m_index;
    }

private:
    T& m_table;
    std::optional<typename T::index_type> m_index;
};

template<class T>
class TableManager
{
public:
    typedef typename T::index_type index_type;
    typedef typename T::entry_type entry_type;

    // конструктор
    TableManager(T& table) : m_table(table)
    {
    }

    // создаёт временную запись в таблице
    EphemeralTableEntry<T> makeEphemeral(std::function<void(typename T::entry_type&)> fEntry)
    {
        return EphemeralTableEntry(m_table, std::move(fEntry));
    }

    // чтение записи таблицы по индексу
    bool getEntry(const index_type& index, InvocableR<void, const index_type&, const entry_type&> auto&& reader) const
    {
        return m_table.get(index, std::forward<decltype(reader)>(reader)).good();
    }

    // обновление записи таблицы по индексу
    bool updateEntry(const index_type& index,
        InvocableR<bool, const index_type&, entry_type&, typename entry_type::ChangeMask&> auto&& updater)
    {
        return m_table.update(index, std::forward<decltype(updater)>(updater)).good();
    }

    // обновление записи таблицы по опциональному индексу
    bool updateEntry(const std::optional<index_type>& index,
        InvocableR<bool, const index_type&, entry_type&, typename entry_type::ChangeMask&> auto&& updater)
    {
        if (!index.has_value())
            return true;

        return updateEntry(index.value(), std::forward<decltype(updater)>(updater));
    }

    // проверка существует ли запись в таблице по индексу
    bool entryExists(const index_type& index) const
    {
        return m_table.get(index, nullptr).good();
    }

    // количество записей в таблице
    unsigned int getCount() const
    {
        return m_table.size();
    }

protected:
    T& m_table;

private:
};

template<class T>
class TableStatUpdater
{
public:
    // оставить заявку на пересчёт полей состояния и статистики записи
    virtual void updateEntryStatistics(const T::index_type& index)
    {
        std::unique_lock lock(m_entry_ses_mutex);

        m_entry_stat_event_signals.insert(index);
    }

    virtual ~TableStatUpdater()
    {
    }

protected:
    // получить очередной индекс записи для которой требуется пересчет статистики
    bool popNextAvailableStatisticsUpdateIndex(T::index_type& index)
    {
        std::unique_lock lock(m_entry_ses_mutex);

        if (m_entry_stat_event_signals.size() == 0)
            return false;

        auto it = m_entry_stat_event_signals.begin();
        index = *it;
        m_entry_stat_event_signals.erase(it);

        return true;
    }

    // получить индексы всех записей для которых требуется пересчет статистики
    std::unordered_set<typename T::index_type> takeStatisticsUpdateIndexes()
    {
        std::unique_lock lock(m_entry_ses_mutex);

        return std::move(m_entry_stat_event_signals);
    }

private:
    mutable std::mutex m_entry_ses_mutex;
    std::unordered_set<typename T::index_type> m_entry_stat_event_signals;
};

}
#endif  // NSSOMI_PROPERTIES_HELPER_CLASSES_H