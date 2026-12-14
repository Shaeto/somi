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

#include <somi/automan.h>
#include <somi/utils/strutil.h>
#include <somi/net/utils.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/action/trigger.h>
#include <somi/data/keyvalues.h>
#include <somi/data/sequence.h>
#include <somi/scripting/library.h>
#include <stdint.h>
#include <time.h>
#include <somi/action/context.h>
#include <somi/conditions/context.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/lru.h>
#include <somi/properties.h>
#include <somi/properties/automationtable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <algorithm>
#include <exception>
#include <iterator>
#include <tuple>

namespace somi
{

namespace automation
{

// максимальный размер кэша инициализированных сценариев
#define MAX_SIZE_STORAGE_CACHE 100
// максимальный размер кэша таблиц данных событий
#define MAX_SIZE_EVENT_CACHE 1000

Manager::Manager(somi::props::AutomationTable& table)
: TableManager<somi::props::AutomationTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_AUTOMAN_LOG)
, m_opened(false)
, m_cache(MAX_SIZE_STORAGE_CACHE)
, m_event_cache(MAX_SIZE_EVENT_CACHE)
, m_cache_version(0)
{
}

Manager::~Manager()
{
    close();
}

bool Manager::open()
{
    if (m_opened)
        return true;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_automationTable().addEventListener(TableEntity<AutomationTable>::EventType::kAny,
        "somi::automation::Manager",
        [this](auto event,
            const auto& index,
            [[maybe_unused]] const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AutomationTable>::EventType::kSet:
                case TableEntity<AutomationTable>::EventType::kRemove:
                {
                    // удаляем измененную запись из общего кэша
                    m_cache.erase(index,
                        [this, &index]([[maybe_unused]] const auto& cache_value)
                        {
                            _somiVLOG_DEBUG("Invalidate automation cache entry %s", std::to_string(index).c_str());
                        });
                    // полностью чистим кэш событий
                    m_event_cache.clear_if(
                        [this]() -> bool
                        {
                            // этот код находится под уникальной блокировкой m_event_cache
                            // даём знать о сбросе кэша
                            m_cache_version++;
                            return true;
                        });
                }
                break;
                default:
                    break;
            }
        });

    m_opened = true;
    _somiLOG_INFO("Opened");

    return true;
}

void Manager::close()
{
    if (!m_opened)
        return;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_automationTable().removeEventListener(
        TableEntity<AutomationTable>::EventType::kAny, "somi::automation::Manager");

    m_opened = false;
    _somiLOG_INFO("Closed");
}

Manager::EventKey::EventKey(
    const somi::net::Address& caller, const somi::net::Address& callee, somi::props::AutomationEntry::Trigger eventID)
: network(caller.toString() + "_" + callee.toString())
, trigger(eventID)
{
}

std::string Manager::EventKey::to_string(const EventKey& t)
{
    std::string s = t.network + "::";
    s += somi::props::AutomationEntry::Trigger_to_string_view(t.trigger);
    return s;
}

void Manager::updateExecutionStats(
    typename somi::props::AutomationTable::index_type index, [[maybe_unused]] const OFCondition& rc)
{
    updateEntry(index,
        []([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.numStarts++;
            change_mask.set(EntryType::FieldIndex::NumStarts);
            entry.lastStart = std::time(nullptr);
            change_mask.set(EntryType::FieldIndex::LastStart);
            return true;
        });
}

bool Manager::findEntry(const somi::net::Address& caller,
    const somi::net::Address& callee,
    somi::props::AutomationEntry::Trigger eventID,
    const std::function<bool(const index_type& index, const entry_type& entry)>& reader)
{
    // список предположительно подходящих для данного события сценариев
    std::vector<typename somi::props::AutomationTable::index_type> entries;

    // нас не интересует номер исходящего порта
    somi::net::Address callerAnyPort = caller;
    callerAnyPort.port(somi::net::Port::Type::any);

    // формируем идентификатор события на основе сетевых параметров и типе триггера
    EventKey key{ callerAnyPort, callee, eventID };

    // запрашиваем список подходящих данному событию сценариев из кэша
    if (!m_event_cache.get(key,
            [&entries](const auto& entries_)
            {
                // есть в кэше, копируем
                entries = entries_;
            }))
    {
        // списка в кэше нет, нужно расчитывать на основе табличных данных
        std::vector<std::tuple<typename somi::props::AutomationTable::index_type, int>> sel;
        unsigned int cache_version = m_cache_version;

        // хранилище url полученного после разрешения имени хоста из TCP адреса
        std::optional<somi::net::Address> opt_callerHostNameAnyPort;
        bool was_resolved = false;

        // опрашиваем основное хранилище и делаем предварительный отбор записей
        m_table.getEach(
            [this, &callerAnyPort, &callee, &opt_callerHostNameAnyPort, &was_resolved, eventID, &sel](
                const auto& idx, const entry_type& e) -> bool
            {
                if (!e.enabled)
                {
                    _somiVLOG_DEBUG("Skipping disabled record %s", std::to_string(idx).c_str());
                    return true;
                }
                // проверяем критерии подбора сценария событию
                if (e.trigger != eventID)
                {
                    _somiVLOG_DEBUG("Skipping record %s due to a trigger type mismatch [%s != %s]",
                        std::to_string(idx).c_str(),
                        std::string(somi::props::AutomationEntry::Trigger_to_string_view(e.trigger)).c_str(),
                        std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str());
                    return true;
                }
                // если в правиле задана маска адреса источника - пытаемся проверить
                // если не задано - считаем за совпадение
                if (e.srcAddress.defined() && !e.srcAddress.matches(callerAnyPort))
                {
                    // нужно обработать вариант когда в правилах задано имя хоста вместо TCP адреса
                    if (e.srcAddress.host().typeof() == somi::net::Host::Type::hostname)
                    {
                        // проверяем необходимость определения имени хоста
                        // возможно мы уже пытались
                        if (!was_resolved)
                        {
                            somi::net::Address callerHostAddr;
                            if (somi::net::Utils::resolveIPToHostName(callerAnyPort, callerHostAddr).good())
                            {
                                opt_callerHostNameAnyPort = callerHostAddr;
                            }
                            was_resolved = true;
                        }

                        // попытка разрешения имени была неуспешной
                        if (!opt_callerHostNameAnyPort.has_value())
                        {
                            _somiVLOG_DEBUG("Skipping record %s due to a caller address mismatch [%s !~ %s]",
                                std::to_string(idx).c_str(),
                                e.srcAddress.toString().c_str(),
                                callerAnyPort.toString().c_str());
                            return true;
                        }

                        // и даже после разрешения имени хоста совпадения не произошло
                        if (!e.srcAddress.matches(*opt_callerHostNameAnyPort))
                        {
                            _somiVLOG_DEBUG("Skipping record %s due to a caller address mismatch [%s !~ %s]",
                                std::to_string(idx).c_str(),
                                e.srcAddress.toString().c_str(),
                                opt_callerHostNameAnyPort->toString().c_str());
                            return true;
                        }
                    }
                    else
                    {
                        _somiVLOG_DEBUG("Skipping record %s due to a caller address mismatch [%s !~ %s]",
                            std::to_string(idx).c_str(),
                            e.srcAddress.toString().c_str(),
                            callerAnyPort.toString().c_str());
                        return true;
                    }
                }
                // если в правиле задана маска адреса локального сервиса - пытаемся проверить
                // если не задано - считаем за совпадение
                if (e.localAddress.defined() && !e.localAddress.matches(callee))
                {
                    _somiVLOG_DEBUG("Skipping record %s due to a callee address mismatch [%s !~ %s]",
                        std::to_string(idx).c_str(),
                        e.localAddress.toString().c_str(),
                        callee.toString().c_str());
                    return true;
                }
                sel.emplace_back(idx, e.order);
                return true;
            });

        // упорядочиваем по критерию заданному пользователем
        std::sort(sel.begin(),
            sel.end(),
            [](const auto& a, const auto& b)
            {
                return std::get<1>(a) < std::get<1>(b);
            });

        std::transform(sel.begin(),
            sel.end(),
            std::back_inserter(entries),
            [](const auto& a)
            {
                return std::get<0>(a);
            });

        bool applied = m_event_cache.set_if(
            key,
            entries,
            [this, cache_version](const auto&, const auto&, const auto*) -> bool
            {
                if (m_cache_version != cache_version)
                {
                    // пока мы делали вычисления версия кэша изменилась
                    // поэтому мы сохранять новое значение не будем
                    // в худшем случае оно будет пересчитано в следующий раз
                    _somiVLOG_DEBUG(
                        "Cache version change detected %u != %u", cache_version, static_cast<unsigned int>(m_cache_version));
                    return false;
                }
                return true;
            },
            [this](const auto& index, [[maybe_unused]] const auto& value)
            {
                // может помочь с настройкой размера кэша
                _somiVLOG_DEBUG("Automation event cache item %s removed", EventKey::to_string(index).c_str());
            });

        if (applied)
        {
            _somiVLOG_DEBUG("Added new event cache item %s, {%s}",
                EventKey::to_string(key).c_str(),
                somi::strutil::joinT<typename somi::props::AutomationTable::index_type>(",",
                    entries,
                    [](const auto& v)
                    {
                        return std::to_string(v);
                    })
                    .c_str());
        }
    }

    // если читатель не указан то просто ориентируемся на размер списка
    if (!reader)
        return entries.size() != 0;

    // у нас есть список предположительно подходящих сценариев
    // осталось спросить у вызывающего что он конкретно хочет
    bool entry_found = false;
    for (const auto& idx : entries)
    {
        if (m_table
                .get(idx,
                    [&reader, &entry_found](const auto& idx_, const entry_type& e)
                    {
                        if (reader(idx_, e))
                            entry_found = true;
                    })
                .bad())
        {
            // запись удалена ? в общем то не проблема
        }
    }

    return entry_found;
}

OFCondition Manager::initScenario(const index_type& index, const entry_type& entry, std::shared_ptr<Scenario>& scn)
{
    if (m_cache.get(index,
            [&scn](const std::shared_ptr<Scenario>& cached_scn)
            {
                // в основном кэше есть инициализированный сценарий
                scn = cached_scn;
            }))
        return EC_Normal;

    // что-ж, время инициализации
    // есть риск массового попадания запросов на один и тот же сценарий в этот участов кода
    // но он должен быстро разрешиться за счет обновления кэша
    // возможно нужна дополнительная блокировка и перепроверка но пока это не выглядит критичным
    bool scn_valid = entry.enabled;
    std::unique_ptr<somi::condition::Interpreter> condition;
    std::unique_ptr<somi::action::Interpreter> action;

    if (scn_valid)
    {
        try
        {
            condition = std::make_unique<somi::condition::Interpreter>(entry.condition);
        }
        catch (const std::exception& e)
        {
            scn_valid = false;
            _somiVLOG_ERR("Invalid condition expression for automation record %s: %s", std::to_string(index).c_str(), e.what());
        }
    }
    if (scn_valid)
    {
        try
        {
            action = std::make_unique<somi::action::Interpreter>(entry.action);
        }
        catch (const std::exception& e)
        {
            scn_valid = false;
            _somiVLOG_ERR("Invalid action expression for automation record %s: %s", std::to_string(index).c_str(), e.what());
        }
    }
    // что-бы там не произошло при инициализации интерпретаторов мы сохраняем результат в кэш
    scn = make_shared<Scenario>(index, scn_valid, std::move(condition), std::move(action));

    // в кэш-хранилище по индексу
    m_cache.set(index,
        scn,
        [this](const auto& entry_index, [[maybe_unused]] const auto& value)
        {
            // может помочь с настройкой размера кэша
            _somiVLOG_DEBUG("Automation cache item %s removed", std::to_string(entry_index).c_str());
        });
    return EC_Normal;
}

OFCondition Manager::allocScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    somi::props::AutomationEntry::Trigger eventID,
    const std::function<void(somi::data::AutomationContainer& data)>& condata,
    std::list<std::shared_ptr<Scenario>>& scns,
    const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    _somiVLLOG_DEBUG(ext,
        "Looking scenario for event %s",
        std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str());

    // ищем подходящие правила автоматизации
    findEntry(caller,
        callee,
        eventID,
        [this, &condata, &scns, eventID, &LOCAL_LOG(ext)](const auto& index, const auto& entry) -> bool
        {
            std::shared_ptr<Scenario> scn_;
            // заказываем инициализацию сценария
            if (initScenario(index, entry, scn_).bad())
                // продолжаем поиск
                return false;
            if (!scn_->valid)
            {
                _somiVLLOG_ERR(ext,
                    "Skipping invalid scenario %s, event %s",
                    std::to_string(scn_->index).c_str(),
                    std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str());
                // продолжаем поиск
                return false;
            }
            // проверяем условие исполнения сценария
            int64_t timeUntilTruth;
            time_t event_time = time(0), event_horizon = event_time + 364 * 24 * 60 * 60;

            somi::data::AutomationContainer data;
            // запрашиваем наполнение контейнера данными необходимыми для исполнения выражения условия
            if (condata != nullptr)
            {
                condata(data);
            }

            somi::condition::Context context(&data, event_time, event_horizon, this, somi::lua::getFactory());

            // это очень объемное сообщение, нужно добавлять уровень TRACE
            // сообщение точно будет содержать PHI!
            // _somiVLLOG_DEBUG(ext, "Condition context: %s", context.toString(true).c_str());

            OFCondition rc = scn_->condition->solve(context, timeUntilTruth);
            if (rc.bad())
            {
                _somiVLLOG_ERR(ext,
                    "Skipping failed scenario %s condition, event %s: %s",
                    std::to_string(scn_->index).c_str(),
                    std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str(),
                    rc.text());
                return false;
            }
            if (timeUntilTruth != 0)
            {
                _somiVLLOG_DEBUG(ext,
                    "Skipping the scenario %s due to a FALSE condition, event %s",
                    std::to_string(scn_->index).c_str(),
                    std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str());
                return false;
            }
            else
            {
                _somiVLLOG_DEBUG(ext,
                    "A suitable automation scenario %s has been found for event %s",
                    std::to_string(scn_->index).c_str(),
                    std::string(somi::props::AutomationEntry::Trigger_to_string_view(eventID)).c_str());
            }
            // подходящая запись найдена, в список её!
            scns.emplace_back(std::move(scn_));
            // возвращаем статус что мы нашли сценарий подходящим
            return true;
        });

    return EC_Normal;
}

OFCondition Manager::eventInDICOMListScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    somi::props::AutomationEntry::Trigger eventID,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    return allocScenario(
        caller,
        callee,
        eventID,
        [&dataset](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&dataset, "dicom", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInDICOMListRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInDICOMListRequestResult(EventInDICOMListRequestContext&&, std::shared_ptr<Scenario>)> task(
        [this, &LOCAL_LOG(ext)](auto request_, auto scn_)
        {
            // подготовка данных и контекста исполнения сценария действий
            somi::data::AutomationContainer data;
            // отдаём владение DICOM данными запроса в контейнер документов контекста автоматизации
            if (request_.dataset.get() != nullptr)
                data.insert(std::move(request_.dataset), "dicom", 0);

            if (request_.list.get() != nullptr)
                data.insert(std::move(*request_.list), "list");

            if (request_.DIMSE_Status.has_value())
                data.insert(request_.DIMSE_Status.value(), "DIMSE_Status", 0);

            if (request_.DIMSE_Details.has_value())
                data.insert(request_.DIMSE_Status.value(), "DIMSE_Details", 0);

            somi::action::Context ctx(
                &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);

            // собственно исполнения сценария в подготовленном контексте
            OFCondition rce = scn_->action->execute(ctx);
            if (rce.bad())
            {
                _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                _somiVLLOG_ERR(
                    ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
            }
            updateExecutionStats(scn_->index, rce);

            EventInDICOMListRequestResult res(scn_->index, rce);

            // забираем данные запроса обратно
            data.take(res.dataset, "dicom", 0);

            // опциональный DIMSE статус
            int DIMSE_Status;
            if (data.take(DIMSE_Status, "DIMSE_Status", 0).good())
            {
                res.DIMSE_Status = DIMSE_Status;
            }

            // опциональное текстовое описание проблемы
            std::string DIMSE_Details;
            if (data.take(DIMSE_Details, "DIMSE_Details", 0).good())
            {
                res.DIMSE_Details = DIMSE_Details;
            }

            // забираем список-результат поиска если он был подготовлен сценарием
            std::vector<std::unique_ptr<somi::data::object>> list2;
            if (data.take(list2, "list").good())
            {
                res.list = std::make_unique<std::vector<std::unique_ptr<somi::data::object>>>(std::move(list2));
            }

            return res;
        });

    task(std::move(request), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInDICOMListResponseTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListResponseContext&& response,
    std::future<EventInDICOMListResponseResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInDICOMListResponseResult(EventInDICOMListResponseContext&&, std::shared_ptr<Scenario>)> task(
        [this, &LOCAL_LOG(ext)](auto response_, auto scn_)
        {
            // подготовка данных и контекста исполнения сценария действий
            somi::data::AutomationContainer data;
            // отдаём без права на владение данные DICOM запроса в контейнер документов контекста автоматизации
            if (response_.dataset != nullptr)
                data.insert(response_.dataset, "dicom", 0);

            // отдаём владение предварительный список результатов DICOM запроса если он уже известен
            if (response_.list.get() != nullptr)
                data.insert(std::move(*response_.list), "list");

            somi::action::Context ctx(
                &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);

            // собственно исполнение сценария в подготовленном контексте
            OFCondition rce = scn_->action->execute(ctx);
            if (rce.bad())
            {
                _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                _somiVLLOG_ERR(
                    ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
            }
            updateExecutionStats(scn_->index, rce);

            EventInDICOMListResponseResult res(scn_->index, rce, response_.dataset);

            // забираем список-результат поиска
            std::vector<std::unique_ptr<somi::data::object>> list2;
            if (data.take(list2, "list").good())
            {
                res.list = std::make_unique<std::vector<std::unique_ptr<somi::data::object>>>(std::move(list2));
            }

            // опциональный DIMSE статус
            int DIMSE_Status;
            if (data.take(DIMSE_Status, "DIMSE_Status", 0).good())
            {
                res.DIMSE_Status = DIMSE_Status;
            }

            // опциональное текстовое описание проблемы
            std::string DIMSE_Details;
            if (data.take(DIMSE_Details, "DIMSE_Details", 0).good())
            {
                res.DIMSE_Details = DIMSE_Details;
            }

            return res;
        });

    task(std::move(response), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventDICOMObjectProcessingTask(std::shared_ptr<Scenario> scn,
    std::unique_ptr<somi::data::object> dataset,
    std::future<EventDICOMObject>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventDICOMObject(std::unique_ptr<somi::data::object>, std::shared_ptr<Scenario>)> task(
        [this, &LOCAL_LOG(ext)](auto dset, auto scn_)
        {
            // подготовка данных и контекста исполнения сценария действий
            somi::data::AutomationContainer data;
            // отдаём владение DICOM данными запроса в контейнер документов контекста автоматизации
            if (dset.get() != nullptr)
                data.insert(std::move(dset), "dicom", 0);

            somi::action::Context ctx(
                &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);

            // собственно исполнения сценария в подготовленном контексте
            OFCondition rce = scn_->action->execute(ctx);
            if (rce.bad())
            {
                _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                _somiVLLOG_ERR(
                    ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
            }
            updateExecutionStats(scn_->index, rce);

            EventDICOMObject res{ scn_->index, rce };

            // забираем данные запроса обратно
            data.take(res.dataset, "dicom", 0);

            return res;
        });

    task(std::move(dataset), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindRequestScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindReq);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventInDICOMListRequestTask(scn, std::move(request), result, logger);
}

OFCondition Manager::eventInDICOMCFindRequest(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListRequestResult> result;
        OFCondition cond = eventInDICOMCFindRequestTask(scn, std::move(request), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCFindRequest scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        request = std::move(r);
    }

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindRequest(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListRequestContext& request,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    if (request.dataset.get() == nullptr)
        return EC_IllegalParameter;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindRequestScenario(caller, callee, *request.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindRequest(scns, request, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindResponseScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindRsp);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindResponseTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListResponseContext&& response,
    std::future<EventInDICOMListResponseResult>& result,
    const SomiLogger* logger)
{
    return eventInDICOMListResponseTask(scn, std::move(response), result, logger);
}

OFCondition Manager::eventInDICOMCFindResponse(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListResponseResult> result;
        OFCondition cond = eventInDICOMCFindResponseTask(scn, std::move(response), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCFindResponse scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        response = std::move(r);
    }
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindResponse(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListResponseContext& response,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindResponseScenario(caller, callee, *response.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindResponse(scns, response, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindWorklistRequestScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindWorklistReq);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindWorklistRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventInDICOMListRequestTask(scn, std::move(request), result, logger);
}

OFCondition Manager::eventInDICOMCFindWorklistRequest(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListRequestResult> result;
        OFCondition cond = eventInDICOMCFindWorklistRequestTask(scn, std::move(request), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(ext,
                "eventInDICOMCFindWorklistRequest scenario [%s] failed: %s",
                std::to_string(scn->index).c_str(),
                r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        request = std::move(r);
    }

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindWorklistRequest(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListRequestContext& request,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    if (request.dataset.get() == nullptr)
        return EC_IllegalParameter;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindWorklistRequestScenario(caller, callee, *request.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindWorklistRequest(scns, request, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindWorklistResponseScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindWorklistRsp);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindWorklistResponseTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListResponseContext&& response,
    std::future<EventInDICOMListResponseResult>& result,
    const SomiLogger* logger)
{
    return eventInDICOMListResponseTask(scn, std::move(response), result, logger);
}

OFCondition Manager::eventInDICOMCFindWorklistResponse(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListResponseResult> result;
        OFCondition cond = eventInDICOMCFindWorklistResponseTask(scn, std::move(response), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(ext,
                "eventInDICOMCFindWorklistResponse scenario [%s] failed: %s",
                std::to_string(scn->index).c_str(),
                r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        response = std::move(r);
    }
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindWorklistResponse(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListResponseContext& response,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindWorklistResponseScenario(caller, callee, *response.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindWorklistResponse(scns, response, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindUPSRequestScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindUPSReq);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindUPSRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventInDICOMListRequestTask(scn, std::move(request), result, logger);
}

OFCondition Manager::eventInDICOMCFindUPSRequest(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListRequestResult> result;
        OFCondition cond = eventInDICOMCFindUPSRequestTask(scn, std::move(request), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCFindUPSRequest scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        request = std::move(r);
    }

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindUPSRequest(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListRequestContext& request,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    if (request.dataset.get() == nullptr)
        return EC_IllegalParameter;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindUPSRequestScenario(caller, callee, *request.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindUPSRequest(scns, request, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindUPSResponseScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCFindUPSRsp);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCFindUPSResponseTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListResponseContext&& response,
    std::future<EventInDICOMListResponseResult>& result,
    const SomiLogger* logger)
{
    return eventInDICOMListResponseTask(scn, std::move(response), result, logger);
}

OFCondition Manager::eventInDICOMCFindUPSResponse(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListResponseResult> result;
        OFCondition cond = eventInDICOMCFindUPSResponseTask(scn, std::move(response), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCFindUPSResponse scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        response = std::move(r);
    }
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCFindUPSResponse(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListResponseContext& response,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCFindUPSResponseScenario(caller, callee, *response.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCFindUPSResponse(scns, response, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCMoveRequestScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCMoveReq);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCMoveRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventInDICOMListRequestTask(scn, std::move(request), result, logger);
}

OFCondition Manager::eventInDICOMCMoveRequest(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListRequestResult> result;
        OFCondition cond = eventInDICOMCMoveRequestTask(scn, std::move(request), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCMoveRequest scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        request = std::move(r);
    }

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCMoveRequest(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListRequestContext& request,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    if (request.dataset.get() == nullptr)
        return EC_IllegalParameter;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCMoveRequestScenario(caller, callee, *request.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCMoveRequest(scns, request, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCMoveResponseScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCMoveObject);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return allocScenario(
        caller,
        callee,
        eventID,
        [&dataset](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&dataset, "dicom", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInDICOMCMoveResponseTask(std::shared_ptr<Scenario> scn,
    std::unique_ptr<somi::data::object> dataset,
    std::future<EventDICOMObject>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventDICOMObjectProcessingTask(scn, std::move(dataset), result, logger);
}

OFCondition Manager::eventInDICOMCMoveResponse(const somi::net::Address& caller,
    const somi::net::Address& callee,
    std::unique_ptr<somi::data::object>& dataset,
    const SomiLogger* logger)
{
    if (dataset.get() == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInDICOMCMoveResponseScenario(caller, callee, *dataset, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventDICOMObject> result;
        cond = eventInDICOMCMoveResponseTask(scn, std::move(dataset), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCMoveResponse scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        dataset = std::move(r.dataset);
    }
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCGetRequestScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCGetReq);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return eventInDICOMListScenario(caller, callee, eventID, dataset, scn, logger);
}

OFCondition Manager::eventInDICOMCGetRequestTask(std::shared_ptr<Scenario> scn,
    EventInDICOMListRequestContext&& request,
    std::future<EventInDICOMListRequestResult>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventInDICOMListRequestTask(scn, std::move(request), result, logger);
}

OFCondition Manager::eventInDICOMCGetRequest(
    std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInDICOMListRequestResult> result;
        OFCondition cond = eventInDICOMCGetRequestTask(scn, std::move(request), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCGetRequest scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        request = std::move(r);
    }

    return EC_Normal;
}

OFCondition Manager::eventInDICOMCGetRequest(const somi::net::Address& caller,
    const somi::net::Address& callee,
    EventInDICOMListRequestContext& request,
    bool& processed,
    const SomiLogger* logger)
{
    processed = false;

    if (request.dataset.get() == nullptr)
        return EC_IllegalParameter;

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
    OFCondition cond = eventInDICOMCGetRequestScenario(caller, callee, *request.dataset, scns, this);
    if (cond.bad())
        return cond;

    cond = eventInDICOMCGetRequest(scns, request, logger);
    if (cond.bad())
        return cond;

    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInDICOMCGetResponseScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomCmdCGetObject);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return allocScenario(
        caller,
        callee,
        eventID,
        [&dataset](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&dataset, "dicom", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInDICOMCGetResponseTask(std::shared_ptr<Scenario> scn,
    std::unique_ptr<somi::data::object> dataset,
    std::future<EventDICOMObject>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventDICOMObjectProcessingTask(scn, std::move(dataset), result, logger);
}

OFCondition Manager::eventInDICOMCGetResponse(const somi::net::Address& caller,
    const somi::net::Address& callee,
    std::unique_ptr<somi::data::object>& dataset,
    const SomiLogger* logger)
{
    if (dataset.get() == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInDICOMCGetResponseScenario(caller, callee, *dataset, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventDICOMObject> result;
        cond = eventInDICOMCGetResponseTask(scn, std::move(dataset), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDICOMCGetResponse scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        dataset = std::move(r.dataset);
    }
    return EC_Normal;
}

OFCondition Manager::eventOutDicomObjectScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::data::object& dataset,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventOutDicomObject);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    // запрашиваем сценарий события
    return allocScenario(
        caller,
        callee,
        eventID,
        [&dataset](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&dataset, "dicom", 0);
        },
        scn,
        logger);
}


OFCondition Manager::eventOutDicomObjectTask(std::shared_ptr<Scenario> scn,
    std::unique_ptr<somi::data::object> dataset,
    std::future<EventDICOMObject>& result,
    const SomiLogger* logger)
{
    // создаем задачу на исполнение и возвращаем её клиенту
    return eventDICOMObjectProcessingTask(scn, std::move(dataset), result, logger);
}

OFCondition Manager::eventOutDicomObject(const somi::net::Address& caller,
    const somi::net::Address& callee,
    std::unique_ptr<somi::data::object>& dataset,
    const SomiLogger* logger)
{
    if (dataset.get() == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventOutDicomObjectScenario(caller, callee, *dataset, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventDICOMObject> result;
        cond = eventOutDicomObjectTask(scn, std::move(dataset), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventOutDicomObject scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        dataset = std::move(r.dataset);
    }
    return EC_Normal;
}

OFCondition Manager::eventInDicomStorageObject(
    const std::string& storage_name, std::unique_ptr<somi::data::object>& dataset, bool& processed, const SomiLogger* logger)
{
    processed = false;

    if (dataset.get() == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<Scenario>> scns;
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInDicomStorageObject);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    OFCondition cond;
    {
        // запрашиваем сценарий события
        const somi::net::Address caller;
        const somi::net::Address callee;

        cond = allocScenario(
            caller,
            callee,
            eventID,
            [&storage_name, &dataset](auto& container)
            {
                container.insert(std::string(storage_name), "storage.name", 0);
                container.insert(dataset.get(), "dicom", 0);
            },
            scns,
            logger);
    }

    if (cond.bad())
        return cond;

    for (auto& scn : scns)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventDICOMObject> result;
        cond = eventDICOMObjectProcessingTask(scn, std::move(dataset), result, logger);
        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInDicomStorageObject scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // забираем обратно данные
        dataset = std::move(r.dataset);
    }
    processed = scns.size() != 0;
    return EC_Normal;
}

OFCondition Manager::eventInHL7AcceptMessageScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message& hl7In,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInHL7AcceptMessage);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    return allocScenario(
        caller,
        callee,
        eventID,
        [&hl7In](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&hl7In, "hl7", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInHL7AcceptMessageTask(std::shared_ptr<Scenario> scn,
    std::unique_ptr<somi::hl7::Message> hl7In,
    std::future<EventInHL7AcceptResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInHL7AcceptResult(std::unique_ptr<somi::hl7::Message>, std::shared_ptr<Scenario> scn)> task(
        [this, &LOCAL_LOG(ext)](auto hl7In_, auto scn_)
        {
            // подготовка данных и контекста исполнения
            somi::data::AutomationContainer data;
            // отдаём владение HL7 сообщением в контейнер документов контекста автоматизации
            if (hl7In_.get() != nullptr)
                data.insert(std::move(hl7In_), "hl7", 0);
            somi::action::Context ctx(
                &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);
            // собственно исполнения сценария в подготовленном контексте
            OFCondition rce = scn_->action->execute(ctx);
            if (rce.bad())
            {
                _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                _somiVLLOG_ERR(
                    ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
            }
            updateExecutionStats(scn_->index, rce);

            std::string ackCode;
            std::string ackCodeReason;
            std::unique_ptr<somi::hl7::Message> ack;

            // забираем сообщение обратно
            data.take(hl7In_, "hl7", 0);
            // опциональный MSA.1 - Acknowledgment Code
            data.take(ackCode, "hl7AckCode", 0);
            // опциональное текстовое описание проблемы
            data.take(ackCodeReason, "hl7AckCodeReason", 0);
            // опциональное ACK сообщение для возврата клиенту
            data.take(ack, "hl7Ack", 0);
            return EventInHL7AcceptResult{
                scn_->index, rce, std::move(hl7In_), std::move(ackCode), std::move(ackCodeReason), std::move(ack)
            };
        });

    task(std::move(hl7In), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInHL7AcceptMessage(const somi::net::Address& caller,
    const somi::net::Address& callee,
    std::unique_ptr<somi::hl7::Message>& hl7In,
    std::string& ackCode,
    std::string& ackCodeReason,
    std::unique_ptr<somi::hl7::Message>& ackMsg,
    const SomiLogger* logger)
{
    if (hl7In == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInHL7AcceptMessageScenario(caller, callee, *hl7In, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInHL7AcceptResult> result;
        cond = eventInHL7AcceptMessageTask(scn, std::move(hl7In), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInHL7AcceptMessage scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // заменяем входящее сообщение на то что выдал сценарий
        hl7In = std::move(r.msg);
        // HL7 сообщение ACK сформированное сценарием, опционально
        ackMsg = std::move(r.ack);
        // берём значение кода подтверждения
        ackCode = r.ackCode;
        // текстовое описание значения кода, опционально
        ackCodeReason = r.ackCodeReason;
    }
    return EC_Normal;
}

OFCondition Manager::eventInHL7ProcessMessageScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message& hl7In,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInHL7ProcessMessage);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    return allocScenario(
        caller,
        callee,
        eventID,
        [&hl7In](auto& container)
        {
            // важно, мы добавляем документ без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            container.insert(&hl7In, "hl7", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInHL7ProcessMessageTask(std::shared_ptr<Scenario> scn,
    const somi::hl7::Message& hl7In,
    std::future<EventInHL7ProcessResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInHL7ProcessResult(const somi::hl7::Message&, std::shared_ptr<Scenario> scn)> task(
        [this, &LOCAL_LOG(ext)](auto hl7In_, auto scn_)
        {
            // подготовка данных и контекста исполнения
            somi::data::AutomationContainer data;
            // отдаём HL7 сообщение (без владения) в контейнер документов контекста автоматизации
            data.insert(&hl7In_, "hl7", 0);
            somi::action::Context ctx(
                &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);
            // собственно исполнения сценария в подготовленном контексте
            OFCondition rce = scn_->action->execute(ctx);
            if (rce.bad())
            {
                _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                _somiVLLOG_ERR(
                    ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
            }
            updateExecutionStats(scn_->index, rce);

            std::string ackCode;
            std::string ackCodeReason;
            std::unique_ptr<somi::hl7::Message> ack;

            // опциональный MSA.1 - Acknowledgment Code
            data.take(ackCode, "hl7AckCode", 0);
            // опциональное текстовое описание проблемы
            data.take(ackCodeReason, "hl7AckCodeReason", 0);
            // опциональное ACK сообщение для возврата клиенту
            data.take(ack, "hl7Ack", 0);
            return EventInHL7ProcessResult{ scn_->index, rce, std::move(ackCode), std::move(ackCodeReason), std::move(ack) };
        });

    task(hl7In, scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInHL7ProcessMessage(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message& hl7In,
    std::string& ackCode,
    std::string& ackCodeReason,
    std::unique_ptr<somi::hl7::Message>& ackMsg,
    const SomiLogger* logger)
{
    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInHL7ProcessMessageScenario(caller, callee, hl7In, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInHL7ProcessResult> result;
        cond = eventInHL7ProcessMessageTask(scn, std::move(hl7In), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(
                ext, "eventInHL7ProcessMessage scenario [%s] failed: %s", std::to_string(scn->index).c_str(), r.rc.text());
            return r.rc;
        }

        // HL7 сообщение ACK сформированное сценарием, опционально
        ackMsg = std::move(r.ack);
        // берём значение кода подтверждения
        ackCode = r.ackCode;
        // текстовое описание значения кода, опционально
        ackCodeReason = r.ackCodeReason;
    }
    return EC_Normal;
}

OFCondition Manager::eventInHL7AcceptAcknowledgmentScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message* hl7In,
    const somi::hl7::Message& hl7Ack,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInHL7AcceptAcknowledgment);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    return allocScenario(
        caller,
        callee,
        eventID,
        [hl7In, &hl7Ack](auto& container)
        {
            // важно, мы добавляем документы без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            if (hl7In)
                container.insert(hl7In, "hl7", 0);
            container.insert(&hl7Ack, "hl7Ack", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInHL7AcceptAcknowledgmentTask(std::shared_ptr<Scenario> scn,
    const somi::hl7::Message* hl7In,
    std::unique_ptr<somi::hl7::Message> hl7Ack,
    std::future<EventInHL7AckResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInHL7AckResult(
        const somi::hl7::Message*, std::unique_ptr<somi::hl7::Message>, std::shared_ptr<Scenario> scn)>
        task(
            [this, &LOCAL_LOG(ext)](auto hl7In_, auto hl7Ack_, auto scn_)
            {
                // подготовка данных и контекста исполнения
                somi::data::AutomationContainer data;
                // регистрируем HL7 сообщение в контейнере документов контекста автоматизации
                if (hl7In_)
                    data.insert(hl7In_, "hl7", 0);
                if (hl7Ack_.get() != nullptr)
                    data.insert(std::move(hl7Ack_), "hl7Ack", 0);
                somi::action::Context ctx(
                    &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);
                // собственно исполнения сценария в подготовленном контексте
                OFCondition rce = scn_->action->execute(ctx);
                if (rce.bad())
                {
                    _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                    _somiVLLOG_ERR(
                        ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                }
                updateExecutionStats(scn_->index, rce);

                std::unique_ptr<somi::hl7::Message> ack;
                // забираем ACK сообщение из контекста обратно
                data.take(ack, "hl7Ack", 0);
                return EventInHL7AckResult{ scn_->index, rce, std::move(ack) };
            });

    task(hl7In, std::move(hl7Ack), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInHL7AcceptAcknowledgment(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message* hl7In,
    std::unique_ptr<somi::hl7::Message>& hl7Ack,
    const SomiLogger* logger)
{
    if (hl7Ack == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInHL7AcceptAcknowledgmentScenario(caller, callee, hl7In, *hl7Ack, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInHL7AckResult> result;
        cond = eventInHL7AcceptAcknowledgmentTask(scn, hl7In, std::move(hl7Ack), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(ext,
                "eventInHL7AcceptAcknowledgment scenario [%s] failed: %s",
                std::to_string(scn->index).c_str(),
                r.rc.text());
            return r.rc;
        }

        if (r.ack != nullptr)
        {
            // забираем обратно данные
            hl7Ack = std::move(r.ack);
        }
    }
    return EC_Normal;
}

OFCondition Manager::eventInHL7ApplicationAcknowledgmentScenario(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message* hl7In,
    const somi::hl7::Message& hl7Ack,
    std::list<std::shared_ptr<Scenario>>& scn,
    const SomiLogger* logger)
{
    constexpr auto eventID_opt
        = somi::props::AutomationEntry::Trigger_from_string_view(somi::action::eventInHL7ApplicationAcknowledgment);
    static_assert(eventID_opt.has_value(), "Invalid trigger event URN!");
    auto eventID = eventID_opt.value();

    return allocScenario(
        caller,
        callee,
        eventID,
        [hl7In, &hl7Ack](auto& container)
        {
            // важно, мы добавляем документы без передачи прав обладания
            // это возможно в данном случае потому что время жизни указателя
            // дольше чем исполнения функции allocScenario
            if (hl7In)
                container.insert(hl7In, "hl7", 0);
            container.insert(&hl7Ack, "hl7Ack", 0);
        },
        scn,
        logger);
}

OFCondition Manager::eventInHL7ApplicationAcknowledgmentTask(std::shared_ptr<Scenario> scn,
    const somi::hl7::Message* hl7In,
    std::unique_ptr<somi::hl7::Message> hl7Ack,
    std::future<EventInHL7AckResult>& result,
    const SomiLogger* logger)
{
    if (scn == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);
    _somiVLLOG_DEBUG(ext, "Preparing task %s for execution", std::to_string(scn->index).c_str());

    std::packaged_task<EventInHL7AckResult(
        const somi::hl7::Message*, std::unique_ptr<somi::hl7::Message>, std::shared_ptr<Scenario> scn)>
        task(
            [this, &LOCAL_LOG(ext)](auto hl7In_, auto hl7Ack_, auto scn_)
            {
                // подготовка данных и контекста исполнения
                somi::data::AutomationContainer data;
                // регистрируем HL7 сообщение в контейнере документов контекста автоматизации
                if (hl7In_)
                    data.insert(hl7In_, "hl7", 0);
                if (hl7Ack_.get() != nullptr)
                    data.insert(std::move(hl7Ack_), "hl7Ack", 0);
                somi::action::Context ctx(
                    &data, nullptr, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);
                // собственно исполнения сценария в подготовленном контексте
                OFCondition rce = scn_->action->execute(ctx);
                if (rce.bad())
                {
                    _somiVLOG_ERR("Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                    _somiVLLOG_ERR(
                        ext, "Failed to execute action scenario %s: %s", std::to_string(scn_->index).c_str(), rce.text());
                }
                updateExecutionStats(scn_->index, rce);

                std::unique_ptr<somi::hl7::Message> ack;
                // опциональное ACK сообщение для возврата клиенту
                data.take(ack, "hl7Ack", 0);
                return EventInHL7AckResult{ scn_->index, rce, std::move(ack) };
            });

    task(hl7In, std::move(hl7Ack), scn);
    result = task.get_future();

    return EC_Normal;
}

OFCondition Manager::eventInHL7ApplicationAcknowledgment(const somi::net::Address& caller,
    const somi::net::Address& callee,
    const somi::hl7::Message* hl7In,
    std::unique_ptr<somi::hl7::Message>& hl7Ack,
    const SomiLogger* logger)
{
    if (hl7Ack == nullptr)
        return EC_IllegalParameter;

    DEFINE_LOCAL_LOG2(ext, logger);

    // запрашиваем список сценариев
    std::list<std::shared_ptr<somi::automation::Manager::Scenario>> req_scn;
    OFCondition cond = eventInHL7ApplicationAcknowledgmentScenario(caller, callee, hl7In, *hl7Ack, req_scn, this);

    if (cond.bad())
        return cond;

    for (auto& scn : req_scn)
    {
        // запрашиваем задачу исполнения сценария
        std::future<somi::automation::Manager::EventInHL7AckResult> result;
        cond = eventInHL7ApplicationAcknowledgmentTask(scn, hl7In, std::move(hl7Ack), result, this);

        if (cond.bad())
            return cond;

        // автоматизация начала исполнение
        // ждём окончания и забираем результат
        auto r = result.get();
        if (r.rc.bad())
        {
            // сценарий завершился неуспешно
            _somiVLLOG_WARN(ext,
                "eventInHL7ApplicationAcknowledgment scenario [%s] failed: %s",
                std::to_string(scn->index).c_str(),
                r.rc.text());
            return r.rc;
        }

        if (r.ack != nullptr)
        {
            // забираем обратно данные
            hl7Ack = std::move(r.ack);
        }
    }
    return EC_Normal;
}

}
}