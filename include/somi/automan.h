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

#ifndef NSSOMI_AUTOMATION_MANAGER_H
#define NSSOMI_AUTOMATION_MANAGER_H

#include <dcmtk/ofstd/ofcond.h>
#include <somi/properties.h>
#include <somi/interface/automation.h>
#include <somi/properties/automationtable.h>
#include <somi/logfactory.h>
#include <somi/dataobj.h>
#include <somi/lru.h>
#include <somi/action/interpreter.h>
#include <somi/conditions/interpreter.h>
#include <somi/hl7/message.h>
#include <somi/net/address.h>
#include <somi/properties/automationentry.h>
#include <somi/properties/index.h>
#include <list>
#include <vector>
#include <string_view>
#include <future>
#include <memory>
#include <mutex>
#include <atomic>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace somi
{
namespace data
{
class AutomationContainer;
}  // namespace data

namespace condition
{
// объявляем somi::condition::Interpreter
class Interpreter;
}

namespace automation
{
// объявляем somi::action::Interpreter
class Interpreter;

class Manager : public somi::TableManager<somi::props::AutomationTable>, public SomiLogger, public somi::automation::IAutomator
{
public:
    // структура всего необходимого для исполнения сценария автоматизации
    struct Scenario
    {
        // индекс записи в исходной таблице сценариев
        somi::props::AutomationTable::index_type index;
        // признак полноценности записи
        bool valid;
        // интерпретатор проверки условий запуска сценария
        std::unique_ptr<somi::condition::Interpreter> condition;
        // интерпретатор действий выполняемых сценарием
        std::unique_ptr<somi::action::Interpreter> action;
    };

public:
    // базовые поля результата исполнения сценария
    struct Result
    {
        // индекс записи сценария
        index_type rule_index;
        // статус результата исполнения
        OFCondition rc;
    };

    // структура полей DIMSE
    struct DIMSE
    {
        // статус исполнения DICOM команды
        std::optional<uint16_t> DIMSE_Status;
        // детали статуса исполнения DICOM команды
        std::optional<std::string> DIMSE_Details;
    };

    // обобщёная структура полей запросов C-Find, C-Move
    struct EventInDICOMListRequestContext : DIMSE
    {
        EventInDICOMListRequestContext() : dataset(), list()
        {
        }

        EventInDICOMListRequestContext(std::unique_ptr<somi::data::object> dataset_) : dataset(std::move(dataset_)), list()
        {
        }

        // набор данных запроса
        std::unique_ptr<somi::data::object> dataset;
        // результирующий список для передачи клиенту
        std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list;
    };

    struct EventInDICOMListRequestResult : Result, EventInDICOMListRequestContext
    {
        EventInDICOMListRequestResult(index_type index_, OFCondition rc_)
        : Result{ index_, rc_ }
        , EventInDICOMListRequestContext()
        {
        }
    };

    // обобщёная структура полей ответа C-Find
    struct EventInDICOMListResponseContext : DIMSE
    {
        EventInDICOMListResponseContext(const somi::data::object* dataset_) : dataset(dataset_)
        {
        }

        EventInDICOMListResponseContext(
            const somi::data::object* dataset_, std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list_)
        : dataset(dataset_)
        , list(std::move(list_))
        {
        }

        // набор данных запроса
        const somi::data::object* dataset;
        // результирующий список для передачи клиенту
        std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list;
    };

    struct EventInDICOMListResponseResult : Result, EventInDICOMListResponseContext
    {
        EventInDICOMListResponseResult(index_type index_, OFCondition rc_, const somi::data::object* dataset_)
        : Result{ index_, rc_ }
        , EventInDICOMListResponseContext(dataset_)
        {
        }
    };

    // результаты обработки единичного объекта DICOM
    struct EventDICOMObject : Result
    {
        EventDICOMObject(index_type index_, OFCondition rc_) : Result{ index_, rc_ }, dataset{}
        {
        }
        // набор данных полученный в результате исполнения сценария
        std::unique_ptr<somi::data::object> dataset;
    };

    struct EventInHL7AcceptResult : Result
    {
        EventInHL7AcceptResult(index_type index_,
            OFCondition rc_,
            std::unique_ptr<somi::hl7::Message> msg_,
            std::string ackCode_,
            std::string ackCodeReason_,
            std::unique_ptr<somi::hl7::Message> ack_)
        : Result{ index_, rc_ }
        , msg{ std::move(msg_) }
        , ackCode{ ackCode_ }
        , ackCodeReason{ ackCodeReason_ }
        , ack{ std::move(ack_) }
        {
        }

        // HL7 сообщение
        std::unique_ptr<somi::hl7::Message> msg;
        // опциональный MSA.1 - Acknowledgment Code
        std::string ackCode;
        // опциональное текстовое описание проблемы
        std::string ackCodeReason;
        // опциональное ACK сообщение для возврата клиенту
        std::unique_ptr<somi::hl7::Message> ack;
    };

    struct EventInHL7ProcessResult : Result
    {
        EventInHL7ProcessResult(index_type index_,
            OFCondition rc_,
            std::string ackCode_,
            std::string ackCodeReason_,
            std::unique_ptr<somi::hl7::Message> ack_)
        : Result{ index_, rc_ }
        , ackCode{ ackCode_ }
        , ackCodeReason{ ackCodeReason_ }
        , ack{ std::move(ack_) }
        {
        }

        // опциональный MSA.1 - Acknowledgment Code
        std::string ackCode;
        // опциональное текстовое описание проблемы
        std::string ackCodeReason;
        // опциональное ACK сообщение для возврата клиенту
        std::unique_ptr<somi::hl7::Message> ack;
    };

    struct EventInHL7AckResult : Result
    {
        EventInHL7AckResult(index_type index_, OFCondition rc_, std::unique_ptr<somi::hl7::Message> ack_)
        : Result{ index_, rc_ }
        , ack{ std::move(ack_) }
        {
        }
        // опциональное ACK сообщение для возврата клиенту
        std::unique_ptr<somi::hl7::Message> ack;
    };

public:
    Manager(somi::props::AutomationTable& table);

    ~Manager() override;

    bool open();

    void close();

    /* группа событий DICOM C-FIND исследования */

    // поиск сценариев для события "входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindRequestScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindRequest(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger);

    // поиск и исполнение сценариев события "входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindRequest(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListRequestContext& request,
        bool& processed,
        const SomiLogger* logger);

    // поиск сценариев для события "ответ на входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindResponseScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "ответ на входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindResponseTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListResponseContext&& response,
        std::future<EventInDICOMListResponseResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "ответ на входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindResponse(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger);

    // поиск и исполнение сценариев события "ответ на входящий C-FIND запрос DICOM"
    OFCondition eventInDICOMCFindResponse(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListResponseContext& response,
        bool& processed,
        const SomiLogger* logger);

    /* группа событий DICOM C-FIND Worklist */

    // поиск сценариев для события "входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistRequestScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistRequest(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger);

    // поиск и исполнение сценариев события "входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistRequest(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListRequestContext& request,
        bool& processed,
        const SomiLogger* logger);

    // поиск сценариев для события "ответ на входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistResponseScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "ответ на входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistResponseTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListResponseContext&& response,
        std::future<EventInDICOMListResponseResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "ответ на входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistResponse(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger);

    // поиск и исполнение сценариев события "ответ на входящий C-FIND Worklist запрос DICOM"
    OFCondition eventInDICOMCFindWorklistResponse(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListResponseContext& response,
        bool& processed,
        const SomiLogger* logger);

    /* группа событий DICOM C-FIND UPS */

    // поиск сценариев для события "входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSRequestScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSRequest(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger);

    // поиск и исполнение сценариев события "входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSRequest(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListRequestContext& request,
        bool& processed,
        const SomiLogger* logger);

    // поиск сценариев для события "ответ на входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSResponseScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "ответ на входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSResponseTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListResponseContext&& response,
        std::future<EventInDICOMListResponseResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "ответ на входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSResponse(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListResponseContext& response, const SomiLogger* logger);

    // поиск и исполнение сценариев события "ответ на входящий C-FIND UPS запрос DICOM"
    OFCondition eventInDICOMCFindUPSResponse(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListResponseContext& response,
        bool& processed,
        const SomiLogger* logger);

    /* группа событий DICOM C-MOVE */

    // поиск сценариев для события "входящий C-MOVE запрос DICOM"
    OFCondition eventInDICOMCMoveRequestScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "входящий C-MOVE запрос DICOM"
    OFCondition eventInDICOMCMoveRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "входящий C-MOVE запрос DICOM"
    OFCondition eventInDICOMCMoveRequest(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger);

    // поиск и исполнение сценариев события "входящий C-MOVE запрос DICOM"
    OFCondition eventInDICOMCMoveRequest(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListRequestContext& request,
        bool& processed,
        const SomiLogger* logger);

    // поиск сценариев для события "исходящий объект данных в ответе команды DICOM C-MOVE"
    OFCondition eventInDICOMCMoveResponseScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "исходящий объект данных в ответе команды DICOM C-MOVE"
    OFCondition eventInDICOMCMoveResponseTask(std::shared_ptr<Scenario> scn,
        std::unique_ptr<somi::data::object> dataset,
        std::future<EventDICOMObject>& result,
        const SomiLogger* logger);

    // поиск и исполнение сценариев события "исходящий объект данных команды DICOM C-STORE"
    OFCondition eventInDICOMCMoveResponse(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::data::object>& dataset,
        const SomiLogger* logger);

    /* группа событий DICOM C-GET */

    // поиск сценариев для события "входящий C-GET запрос DICOM"
    OFCondition eventInDICOMCGetRequestScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "входящий C-GET запрос DICOM"
    OFCondition eventInDICOMCGetRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // исполнение уже найденных сценариев события "входящий C-GET запрос DICOM"
    OFCondition eventInDICOMCGetRequest(
        std::list<std::shared_ptr<Scenario>>& scns, EventInDICOMListRequestContext& request, const SomiLogger* logger);

    // поиск и исполнение сценариев события "входящий C-GET запрос DICOM"
    OFCondition eventInDICOMCGetRequest(const somi::net::Address& caller,
        const somi::net::Address& callee,
        EventInDICOMListRequestContext& request,
        bool& processed,
        const SomiLogger* logger);

    // поиск сценариев для события "исходящий объект данных в ответе команды DICOM C-GET"
    OFCondition eventInDICOMCGetResponseScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "исходящий объект данных в ответе команды DICOM C-GET"
    OFCondition eventInDICOMCGetResponseTask(std::shared_ptr<Scenario> scn,
        std::unique_ptr<somi::data::object> dataset,
        std::future<EventDICOMObject>& result,
        const SomiLogger* logger);

    // поиск и исполнение сценариев события "исходящий объект данных команды DICOM C-GET"
    OFCondition eventInDICOMCGetResponse(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::data::object>& dataset,
        const SomiLogger* logger);

    /* группа событий DICOM C-STORE */

    // поиск сценариев для события "исходящий объект данных команды DICOM C-STORE"
    OFCondition eventOutDicomObjectScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "исходящий объект данных команды DICOM C-STORE"
    OFCondition eventOutDicomObjectTask(std::shared_ptr<Scenario> scn,
        std::unique_ptr<somi::data::object> dataset,
        std::future<EventDICOMObject>& result,
        const SomiLogger* logger);

    // поиск и исполнение сценариев события "исходящий объект данных команды DICOM C-STORE"
    OFCondition eventOutDicomObject(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::data::object>& dataset,
        const SomiLogger* logger) override;

    /* группа событий хранилища данных */

    // поиск и исполнение сценариев для события "в хранилище новый документ типа DICOM объект"
    OFCondition eventInDicomStorageObject(const std::string& storage_name,
        std::unique_ptr<somi::data::object>& dataset,
        bool& processed,
        const SomiLogger* logger);

    /* группа событий посвященных обработке HL7 */

    // поиск сценариев для события "регистрация входящего сообщения HL7"
    OFCondition eventInHL7AcceptMessageScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message& hl7In,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария события "регистрация входящего сообщения HL7"
    OFCondition eventInHL7AcceptMessageTask(std::shared_ptr<Scenario> scn,
        std::unique_ptr<somi::hl7::Message> hl7In,
        std::future<EventInHL7AcceptResult>& result,
        const SomiLogger* logger);

    // исполнение сценариев события "регистрация входящего сообщения HL7"
    OFCondition eventInHL7AcceptMessage(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::hl7::Message>& hl7In,
        std::string& ackCode,
        std::string& ackCodeReason,
        std::unique_ptr<somi::hl7::Message>& ackMsg,
        const SomiLogger* logger);

    // поиск сценариев для события "обработка принятого сообщения HL7 приложением"
    OFCondition eventInHL7ProcessMessageScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message& hl7In,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "отправка подтверждения получения HL7 сообщения"
    OFCondition eventInHL7ProcessMessageTask(std::shared_ptr<Scenario> scn,
        const somi::hl7::Message& hl7In,
        std::future<EventInHL7ProcessResult>& result,
        const SomiLogger* logger);

    // исполнение сценариев события "обработка принятого сообщения HL7 приложением"
    OFCondition eventInHL7ProcessMessage(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message& hl7In,
        std::string& ackCode,
        std::string& ackCodeReason,
        std::unique_ptr<somi::hl7::Message>& ackMsg,
        const SomiLogger* logger);

    // поиск сценариев для события "отправка подтверждения получения HL7 сообщения"
    OFCondition eventInHL7AcceptAcknowledgmentScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message* hl7In,
        const somi::hl7::Message& hl7Ack,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "отправка подтверждения получения HL7 сообщения"
    OFCondition eventInHL7AcceptAcknowledgmentTask(std::shared_ptr<Scenario> scn,
        const somi::hl7::Message* hl7In,
        std::unique_ptr<somi::hl7::Message> hl7Ack,
        std::future<EventInHL7AckResult>& result,
        const SomiLogger* logger);

    // исполнение сценариев события "отправка подтверждения получения HL7 сообщения"
    OFCondition eventInHL7AcceptAcknowledgment(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message* hl7In,
        std::unique_ptr<somi::hl7::Message>& hl7Ack,
        const SomiLogger* logger);

    // поиск сценариев для события "отправка подтверждения обработки HL7 сообщения"
    OFCondition eventInHL7ApplicationAcknowledgmentScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message* hl7In,
        const somi::hl7::Message& hl7Ack,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // запрос исполнителя сценария для события "отправка подтверждения обработки HL7 сообщения"
    OFCondition eventInHL7ApplicationAcknowledgmentTask(std::shared_ptr<Scenario> scn,
        const somi::hl7::Message* hl7In,
        std::unique_ptr<somi::hl7::Message> hl7Ack,
        std::future<EventInHL7AckResult>& result,
        const SomiLogger* logger);

    // исполнение сценариев события "отправка подтверждения обработки HL7 сообщения"
    OFCondition eventInHL7ApplicationAcknowledgment(const somi::net::Address& caller,
        const somi::net::Address& callee,
        const somi::hl7::Message* hl7In,
        std::unique_ptr<somi::hl7::Message>& hl7Ack,
        const SomiLogger* logger);

protected:
    /// обобщенные методы обработки DICOM запросов поиска по спискам

    // поиск сценариев для DICOM Query
    OFCondition eventInDICOMListScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        somi::props::AutomationEntry::Trigger eventID,
        const somi::data::object& dataset,
        std::list<std::shared_ptr<Scenario>>& scn,
        const SomiLogger* logger);

    // превращение сценария для запроса DICOM Query в задачу
    OFCondition eventInDICOMListRequestTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListRequestContext&& request,
        std::future<EventInDICOMListRequestResult>& result,
        const SomiLogger* logger);

    // превращение сценария для ответа на DICOM Query в задачу
    OFCondition eventInDICOMListResponseTask(std::shared_ptr<Scenario> scn,
        EventInDICOMListResponseContext&& response,
        std::future<EventInDICOMListResponseResult>& result,
        const SomiLogger* logger);

    // превращение сценария обработки единичного DICOM объекта в задачу
    OFCondition eventDICOMObjectProcessingTask(std::shared_ptr<Scenario> scn,
        std::unique_ptr<somi::data::object> dataset,
        std::future<EventDICOMObject>& result,
        const SomiLogger* logger);

private:
    /** Поиск правил автоматизации по параметрам события
     * @param caller - адрес вызывающего клиента
     * @param callee - адрес вызываемого сервиса
     * @param eventID - идентификатор события
     * @param reader - функция получающая данные каждой предварительно
     * выбранной записи и решающая - подходит сценарий или нет
     * @return true если найден хотя бы один подходящий сценарий
     */
    bool findEntry(const somi::net::Address& caller,
        const somi::net::Address& callee,
        somi::props::AutomationEntry::Trigger eventID,
        const std::function<bool(const index_type& index, const entry_type& entry)>& reader);

    /** Получение инициализированного сценария автоматизации по индексу
     * @param index - индекс записи в хранилище
     * @param entry - данные записи
     * @param[out] scn - инициализированный сценарий
     * @return EC_Normal если успех или код ошибки
     */
    OFCondition initScenario(const index_type& index, const entry_type& entry, std::shared_ptr<Scenario>& scn);

    /** Получение списка инициализированных сценариев автоматизации по событию
     * @param caller - адрес вызывающего клиента
     * @param callee - адрес вызываемого сервиса
     * @param eventID - идентификатор события
     * @param condata - опционально функция заполнения
     *   контейнера данных для контекста запуска условия
     * @param[out] scn - список структур с деталями сценариев
     * @return EC_Normal если успех или код ошибки
     */
    OFCondition allocScenario(const somi::net::Address& caller,
        const somi::net::Address& callee,
        somi::props::AutomationEntry::Trigger eventID,
        const std::function<void(somi::data::AutomationContainer& data)>& condata,
        std::list<std::shared_ptr<Scenario>>& scns,
        const SomiLogger* logger);

private:
    // ключ по которому кэшируются данные события
    struct EventKey
    {
        EventKey(
            const somi::net::Address& caller, const somi::net::Address& callee, somi::props::AutomationEntry::Trigger eventID);

        static std::string to_string(const EventKey& t);

        std::string network;
        somi::props::AutomationEntry::Trigger trigger;

        bool operator==(const EventKey& other) const = default;
    };

    struct EventKeyHasher
    {
        std::size_t operator()(const EventKey& ek) const noexcept
        {
            std::size_t h1 = std::hash<std::string>{}(ek.network);
            std::size_t h2 = std::hash<somi::props::AutomationEntry::Trigger>{}(ek.trigger);
            // формула взята из обсуждений на cppreference
            return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2));
        }
    };

private:
    bool m_opened;

    // основной кэш готовых к работе правил автоматизации по индексу в исходной таблице (MT-безопасен)
    somi::LRUCache<typename somi::props::AutomationTable::index_type, std::shared_ptr<Scenario>, true> m_cache;

    // вспомогательный кэш списков всех подходящих событию сценариев
    somi::LRUCache<EventKey, std::vector<typename somi::props::AutomationTable::index_type>, true, EventKeyHasher>
        m_event_cache;

    // число характеризующее номер "версии" содержимого кэша
    // увеличивается при изменении данных от которых зависит его состояние
    // позволяет соответственно реагировать коду полагающемуся на кэш(и)
    std::atomic<unsigned int> m_cache_version;

    // фиксируем в статистике правила факт исполнения
    void updateExecutionStats(typename somi::props::AutomationTable::index_type index, const OFCondition& rc);
};

}
}
#endif  // NSSOMI_AUTOMATION_MANAGER_H