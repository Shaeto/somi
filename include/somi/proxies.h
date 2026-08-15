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

#ifndef NSSOMI_PROXY_RULES_H
#define NSSOMI_PROXY_RULES_H

#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/dataobj.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/proxytable.h>

class SomiProxyManager : public somi::TableManager<somi::props::ProxyTable>, public SomiLogger
{
public:
    SomiProxyManager(somi::props::ProxyTable& table);

    ~SomiProxyManager() override;

    bool open();

    bool getEntry(const index_type& index, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool isProxyRequest(const std::string& SOPClass,
        const somi::net::DicomSession& session,
        const somi::data::object& req,
        index_type& rule_index) const;

    static std::string entryName(const index_type& index, const entry_type& entry);

private:
    bool matches(const entry_type& entry,
        const std::string& SOPClass,
        const somi::net::DicomSession& session,
        const somi::data::object& mo,
        bool& ruleResult,
        int64_t& ruleDelayInSeconds) const;
};

#endif  // NSSOMI_PROXY_RULES_H