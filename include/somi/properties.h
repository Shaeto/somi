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

#ifndef NSSOMI_PROPERTIES_HELPER_CLASSES_H
#define NSSOMI_PROPERTIES_HELPER_CLASSES_H

#include <utility>
#include <memory>
#include <mutex>
#include <vector>
#include <functional>
#include <unordered_set>
#include <optional>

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
    bool getEntry(
        const index_type& index, const std::function<void(const index_type& index, const entry_type& entry)>& reader) const
    {
        return m_table.get(index, reader).good();
    }

    // обновление записи таблицы по индексу
    bool updateEntry(const index_type& index, const std::function<bool(const index_type& index, entry_type& entry)>& updater)
    {
        return m_table.update(index, updater).good();
    }

    // обновление записи таблицы по опциональному индексу
    bool updateEntry(
        const std::optional<index_type>& index, const std::function<bool(const index_type& index, entry_type& entry)>& updater)
    {
        if (!index.has_value())
            return true;

        return updateEntry(index.value(), updater);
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