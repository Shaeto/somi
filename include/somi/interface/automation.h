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

#ifndef NSSOMI_INTERFACES_AUTOMATION_H
#define NSSOMI_INTERFACES_AUTOMATION_H

#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>

#include <somi/dataobj.h>

#include <string>
#include <string_view>

namespace somi
{
namespace automation
{

struct DelayedParams
{
    int filterId = 0;
    std::string actionId;
    int delay = 0;
    std::string filterName;
    std::string filterRefUid;
};

class IAutomator
{
public:
    virtual ~IAutomator() {}

    virtual OFCondition eventOutDicomObject(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::data::object>& dataset,
        const SomiLogger* logger)
        = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_AUTOMATION_H