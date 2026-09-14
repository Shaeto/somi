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

#ifndef SOMI_DATA_AUTOMATION_CONTEXT_H
#define SOMI_DATA_AUTOMATION_CONTEXT_H

#include <memory>

#include <somi/data/container.h>

namespace somi
{

namespace data
{

class Context
{
public:
    Context(somi::data::AutomationContainer* data) : m_data(data)
    {
        if (m_data == nullptr)
        {
            // если внешний контейнер данных не предоставлен создаем локальный
            m_my_data = std::make_unique<somi::data::AutomationContainer>();
            m_data = m_my_data.get();
        }
    }

    somi::data::AutomationContainer& data() const
    {
        // конструктор гарантирует наличие указателя
        return *m_data;
    }

    const somi::data::AutomationContainer& cdata() const
    {
        // конструктор гарантирует наличие указателя
        return *m_data;
    }

    virtual ~Context()
    {
    }

protected:
private:
    somi::data::AutomationContainer* m_data;
    std::unique_ptr<somi::data::AutomationContainer> m_my_data;
};

}
}
#endif