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

#ifndef NSSOMI_PROPERTIES_SUBSCRIPTION_H
#define NSSOMI_PROPERTIES_SUBSCRIPTION_H

#include <json/value.h>

#include <somi/properties/entity.h>

namespace somi
{

namespace props
{

class subscription
{
public:
    subscription()
    {
    }

    virtual ~subscription()
    {
    }

private:
};

template<typename T>
class table_subscription : public subscription
{
public:
    table_subscription(T& entity) : subscription(), entity_(entity)
    {
    }

private:
    T& entity_;
};

}
}
#endif  // NSSOMI_PROPERTIES_SUBSCRIPTION_H