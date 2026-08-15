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