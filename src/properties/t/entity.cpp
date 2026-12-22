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

#include <somi/tests/test.h>
#include <somi/properties/aelocaltable.h>
#include <somi/properties/entity.h>

NSTEST(PROPENTITY)
{
    std::vector<std::string> events;

    using namespace somi::props;

    TableEntity<AeLocalTable> entity(std::chrono::milliseconds{ 100 });
    entity.addEventListener(TableEntity<AeLocalTable>::EventType::kAny,
        "TestListener",
        [&events]([[maybe_unused]] auto event,
            [[maybe_unused]] const auto& index,
            [[maybe_unused]] const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AeLocalTable>::EventType::kLoad:
                    events.push_back("load:" + std::to_string(index));
                    break;
                case TableEntity<AeLocalTable>::EventType::kAdd:
                    events.push_back("add:" + std::to_string(index));
                    break;
                case TableEntity<AeLocalTable>::EventType::kSet:
                    events.push_back("set:" + std::to_string(index));
                    break;
                case TableEntity<AeLocalTable>::EventType::kUpdate:
                    events.push_back("update:" + std::to_string(index));
                    break;
                case TableEntity<AeLocalTable>::EventType::kRemove:
                    events.push_back("remove:" + std::to_string(index));
                    break;
                case TableEntity<AeLocalTable>::EventType::kAny:
                    break;
            }
        });

    NSCHECK(entity
            .add(1,
                [](const auto&, auto& entry, auto&)
                {
                    entry.address = somi::net::Address("dicom://*:1");
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity
            .add(2,
                [](const auto&, auto& entry, auto&)
                {
                    entry.address = somi::net::Address("dicom://*:2");
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity
            .add(3,
                [](const auto&, auto& entry, auto&)
                {
                    entry.address = somi::net::Address("dicom://*:3");
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity
            .set(3,
                [](const auto&, auto&, auto&)
                {
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity
            .set(2,
                [](const auto&, auto&, auto&)
                {
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity
            .set(1,
                [](const auto&, auto&, auto&)
                {
                    return EC_Normal;
                })
            .good());
    NSCHECK(entity.remove(1, nullptr).good());
    NSCHECK(entity.remove(3, nullptr).good());
    NSCHECK(entity.remove(2, nullptr).good());

    entity.dispatchEvents();
    NSCHECK((events
        == std::vector<std::string>{
            "add:1", "set:1", "remove:1", "add:2", "set:2", "remove:2", "add:3", "set:3", "remove:3" }));

    return 0;
}
