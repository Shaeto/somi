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

#ifndef NSSOMI_DOCUMENTS_META_H
#define NSSOMI_DOCUMENTS_META_H

#include <somi/documents/content_type.h>

namespace somi
{

namespace document
{

// this class is representing the document meta
class Meta
{
public:
    Meta()
    {
        m_created = 0;
        m_updated = 0;
    }

    Meta(std::string urn, int64_t created, int64_t updated, std::string url, std::string content_type)
    : m_urn(urn)
    , m_created(created)
    , m_updated(updated)
    , m_url(url)
    , m_content_type(content_type)
    {
        if (m_created > m_updated)
            m_updated = m_created;
    }

    int64_t created() const
    {
        return m_created;
    }

    int64_t updated() const
    {
        return m_updated;
    }

    const std::string& urn() const
    {
        return m_urn;
    }

    const std::string& url() const
    {
        return m_url;
    }

    const ContentType& content_type() const
    {
        return m_content_type;
    }

private:
    /// document urn
    std::string m_urn;

    /// date of creation
    int64_t m_created;

    /// date of modification
    int64_t m_updated;

    /// document url
    std::string m_url;

    /// document content type
    ContentType m_content_type;
};

}
}
#endif