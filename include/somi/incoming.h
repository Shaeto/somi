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