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
