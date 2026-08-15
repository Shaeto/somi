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

#ifndef NSSOMI_INTERFACES_LOGGER_H
#define NSSOMI_INTERFACES_LOGGER_H

#include <somi/net/session.h>

namespace somi
{
namespace log
{

class IAccessLogger
{
public:
    virtual ~IAccessLogger() {}

    virtual void OnDicomInStart(const somi::net::DicomSession& session) const = 0;

    virtual void OnDicomInEnd(const somi::net::DicomSession& session) const = 0;

    virtual void OnDicomOutStart(const somi::net::DicomSession& session) const = 0;

    virtual void OnDicomOutEnd(const somi::net::DicomSession& session) const = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_LOGGER_H