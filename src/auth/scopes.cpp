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

#include <somi/auth/scopes.h>

#include <unordered_map>

namespace somi
{
namespace access
{

struct AllTopics
{
    AllTopics()
    {
        for (const auto& v : topic_scope_array) {
            standard[v.first] = Scope(v.second);
        }
    }

    std::unordered_map<std::string_view, Scope> standard;
    Scope empty;
};

const Scope&
topic_to_scope(std::string_view topic)
{
    static AllTopics all_topics;

    const auto it = all_topics.standard.find(topic);
    if (it == all_topics.standard.end())
        return all_topics.empty;

    return it->second;
}

}  // namespace access
}  // namespace somi
