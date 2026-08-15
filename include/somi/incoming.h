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

#ifndef NSSOMI_INCOMING_H
#define NSSOMI_INCOMING_H

#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/incomingcalltable.h>
#include <stdint.h>
#include <somi/properties/index.h>
#include <optional>
#include <string_view>

namespace somi
{
namespace incoming
{

// класс обслуживание идентификатора временной записи в таблице входящих запросов
typedef somi::EphemeralTableEntry<somi::props::IncomingCallTable> CallEntry;

// менеджер состояния запросов на обслуживание сервисами СОМИ
class CallManager : public somi::TableManager<somi::props::IncomingCallTable>
{
public:
    CallManager(somi::props::IncomingCallTable& table);

    bool open();

    // создаёт запись в таблице
    CallEntry makeEntry();

    // обновление полей статистики объёмов и количества данных
    void updateExpectedData(const index_type& index, uint64_t value, bool add);
    void updateProcessedData(const index_type& index, uint64_t value, bool add);
    void updateExpectedObjects(const index_type& index, uint64_t value, bool add);

    void updateProcessedObjects(const index_type& index, uint64_t value, bool add);
    void updateProcessedObjects(const std::optional<index_type>& index, uint64_t value, bool add)
    {
        if (index.has_value())
        {
            updateProcessedObjects(index.value(), value, add);
        }
    }

    // обновление текстового описания текущей операции или данных
    void updateDescription(const index_type& index, std::string_view value);
    void updateDescription(const std::optional<index_type>& index, std::string_view value)
    {
        if (index.has_value())
        {
            updateDescription(index.value(), value);
        }
    }

protected:
private:
};

}
}
#endif /* NSSOMI_INCOMING_H */