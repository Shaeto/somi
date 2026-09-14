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