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

#include <chrono>
#include <list>
#include <map>
#include <tuple>
#include <mutex>
#include <atomic>

#include <somi/properties/table.h>
#include <somi/properties/scalar.h>

namespace somi
{

namespace props
{

// надстройка над таблицей обеспечивающая механизм подписки многих клиентов на события происходящие с данными
// класс обеспечивает объединение перекрывающихся событий и возможность периодизации отправки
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
    /**
     * @brief Конструирует таблицу "T" с возможностью подписки и заданными интервалами отправки событий
     *
     * @params freq_update_event Периодичность отправки события типа "update" в миллисекундах (0 - без задержки)
     */
    explicit TableEntity(std::chrono::milliseconds update_event_freq)
    : T()
    , has_any_handler_(false)
    , update_event_last_time_{}
    , update_event_freq_(update_event_freq)
    , clean_events_last_time_{}
    , clean_events_freq_(std::chrono::milliseconds{10000})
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

    // доставляет до подписчиков все подходящие сообщения
    // из очереди сообщения удаляет только этот метод!
    void dispatchEvents()
    {
        std::optional<bool> send_update_events;

        // обходим карту индексов записей для которых есть зарегистрированные события
        for (auto& [entry_index, entry_events] : events_)
        {
            // начинаем обход событий конкретной записи
            auto it = entry_events.begin();
            while (1)
            {
                std::optional<typename decltype(entry_events)::value_type> event;

                // проверяем очередное событие в списке
                if (it == entry_events.end())
                {
                    // конец списка и, соотвественно, цикла
                    break;
                }
                const auto& event_ = *it;
                if (std::get<0>(event_) == EventType::kUpdate)
                {
                    if (!send_update_events.has_value())
                        // время определиться что делать с этим типом событий
                        send_update_events = getSendUpdateEvent();

                    if (!send_update_events.value())
                    {
                        // не время для update, переходим к следующему
                        it = std::next(it);
                        continue;
                    }
                }

                // забираем событие из очереди
                event = std::move(*it);
                // переходим к следующему
                it = entry_events.erase(it);

                if (event.has_value())
                {
                    // отправляем событие всем слушателям
                    std::lock_guard lock(mutex_l_);
                    for (const auto& f : handlers_)
                    {
                        const auto& e = event.value();
                        if (std::get<0>(f) == EventType::kAny || std::get<0>(f) == std::get<0>(e))
                        {
                            // подписчик, получай событие
                            std::get<2>(f)(std::get<0>(e), entry_index, std::get<1>(e), std::get<2>(e), std::get<3>(e));
                        }
                    }
                }
            }
        }

        // переносим события из incoming_ в рабочую карту событий
        {
            std::lock_guard<std::mutex> lock(mutex_e_);
            for (auto& r : incoming_)
            {
                // по идентификатору записи находим или создаём очередь в карте
                auto [it, inserted] = events_.try_emplace(std::move(std::get<0>(r)));
                if (std::get<1>(r) == EventType::kUpdate)
                {
                    // событие update может находиться в очереди только если других типов событий в ней нет
                    if (!it->second.empty())
                    {
                        // есть другие события, обновляем у последнего в очереди данные по маске
                        std::get<1>(it->second.back())
                            .update(std::get<2>(it->second.back()), std::move(std::get<2>(r)), std::get<3>(r));
                        continue;
                    }
                }
                else
                {
                    // все прочие события при нахождении update в конце очереди убирают его
                    if (!it->second.empty() && std::get<0>(it->second.back()) == EventType::kUpdate)
                    {
                        it->second.pop_back();
                    }
                }
                it->second.emplace_back(
                    std::get<1>(r), std::move(std::get<2>(r)), std::move(std::get<3>(r)), std::move(std::get<4>(r)));
            }
            incoming_.clear();
        }
        // периодически очищаем карту от пустых очередей
        cleanEvents();
    }

protected:
    void eventLoad(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventLoad(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        incoming_.emplace_back(index, EventType::kLoad, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventAdd(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventAdd(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        incoming_.emplace_back(index, EventType::kAdd, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventSet(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventSet(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        incoming_.emplace_back(index, EventType::kSet, entry, T::entry_type::all_fields_mask, entry_meta);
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
        incoming_.emplace_back(index, EventType::kUpdate, entry, T::entry_type::all_fields_mask, entry_meta);
    }

    void eventRemove(
        const typename T::index_type& index, const typename T::entry_type& entry, const EntryMeta& entry_meta) override
    {
        T::eventRemove(index, entry, entry_meta);
        if (!has_any_handler_.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex_e_);
        incoming_.emplace_back(index, EventType::kRemove, entry, T::entry_type::all_fields_mask, entry_meta);
    }

private:
    // блокировка для списка слушателей
    std::mutex mutex_l_;
    // блокировка для очереди входящих событий
    std::mutex mutex_e_;

    // список слушателей
    std::list<std::tuple<const EventType, const std::string, const Handler>> handlers_;

    // карта списков событий для каждого идентификатора записи
    std::map<typename T::index_type,
        std::list<std::tuple<EventType, typename T::entry_type, typename T::entry_type::ChangeMask, EntryMeta>>>
        events_;

    // список входящих событий
    std::list<
        std::tuple<typename T::index_type, EventType, typename T::entry_type, typename T::entry_type::ChangeMask, EntryMeta>>
        incoming_;

    std::atomic<bool> has_any_handler_;

    // время последней отсылки событий типа update
    std::chrono::steady_clock::time_point update_event_last_time_;
    // частота отправки событий типа update
    std::chrono::milliseconds update_event_freq_;

    // время последней очистки карты очередей сообщений
    std::chrono::steady_clock::time_point clean_events_last_time_;
    // частота очистки карты очередей сообщений
    std::chrono::milliseconds clean_events_freq_;

    bool getSendUpdateEvent()
    {
        // вычисляем нужно ли посылать события типа update
        if (update_event_freq_ == std::chrono::milliseconds::zero())
            // интервал не задан, всегда посылаем
            return true;

        // интервал задан
        if (update_event_last_time_ == std::chrono::steady_clock::time_point{})
        {
            // последнее время посылки неизвестно, посылаем
            update_event_last_time_ = std::chrono::steady_clock::now();
            return true;
        }

        auto currentTime = std::chrono::steady_clock::now();
        auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - update_event_last_time_);

        if (delta < update_event_freq_)
        {
            // время не пришло
            return false;
        }

        // посылаем, запоминаем время отсылки
        update_event_last_time_ = currentTime;
        return true;
    }

    // периодически очищает карту очередей сообщений от пустых очередей
    void cleanEvents()
    {
        bool start_clean = false;

        if (clean_events_last_time_ == std::chrono::steady_clock::time_point{})
        {
            clean_events_last_time_ = std::chrono::steady_clock::now();
            start_clean = true;
        }
        else
        {
            auto currentTime = std::chrono::steady_clock::now();
            auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - clean_events_last_time_);

            if (delta >= clean_events_freq_)
            {
                clean_events_last_time_ = std::chrono::steady_clock::now();
                start_clean = true;
            }
        }
        if (start_clean)
        {
            auto it = events_.begin();
            while (it != events_.end())
            {
                if (it->second.empty())
                {
                    it = events_.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }
    }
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
    explicit ScalarEntity(std::chrono::milliseconds update_event_freq)
    : has_any_handler_(false)
    , update_event_last_time_{}
    , update_event_freq_(update_event_freq)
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
        std::optional<typename decltype(events_)::value_type> event;

        {
            // проверяем состояние события
            std::lock_guard<std::mutex> lock(mutex_e_);
            if (!events_.has_value())
                // события нет
                return;

            if (std::get<0>(events_.value()) == EventType::kUpdate && !getSendUpdateEvent())
                // не время для update
                return;

            // забираем событие
            event = std::move(events_);
            // сбрасываем состояние хранилища
            events_.reset();
        }

        if (event.has_value())
        {
            // отправляем событие всем слушателям
            std::lock_guard lock(mutex_l_);
            for (const auto& f : handlers_)
            {
                const auto& e = event.value();
                if (std::get<0>(f) == EventType::kAny || std::get<0>(f) == std::get<0>(e))
                {
                    // подписчик, получай событие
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
        if (events_.has_value())
        {
            // активное событие еще не доставлено
            // в таком update не меняет тип события а только значения
            std::get<1>(events_.value()) = scalar;
            std::get<2>(events_.value()) = scalar_meta;
        }
        else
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

    // список подписчиков
    std::list<std::tuple<EventType, std::string, const Handler>> handlers_;

    // событие
    std::optional<std::tuple<EventType, typename T::scalar_type, ScalarMeta>> events_;

    std::atomic<bool> has_any_handler_;

    std::chrono::steady_clock::time_point update_event_last_time_;
    std::chrono::milliseconds update_event_freq_;

    bool getSendUpdateEvent()
    {
        // вычисляем нужно ли посылать события типа update
        if (update_event_freq_ == std::chrono::milliseconds::zero())
            // интервал не задан, всегда посылаем
            return true;

        // интервал задан
        if (update_event_last_time_ == std::chrono::steady_clock::time_point{})
        {
            // последнее время посылки неизвестно, посылаем
            update_event_last_time_ = std::chrono::steady_clock::now();
            return true;
        }

        auto currentTime = std::chrono::steady_clock::now();
        auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - update_event_last_time_);

        if (delta < update_event_freq_)
        {
            // время не пришло
            return false;
        }

        // посылаем, запоминаем время отсылки
        update_event_last_time_ = currentTime;
        return true;
    }
};

}  // namespace props
}  // namespace somi
#endif  // NSSOMI_PROPERTIES_ENTITY_H