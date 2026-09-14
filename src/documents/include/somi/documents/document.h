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

#ifndef NSSOMI_DOCUMENTS_DOCUMENT_H
#define NSSOMI_DOCUMENTS_DOCUMENT_H

#include <somi/documents/data.h>
#include <somi/documents/meta.h>

namespace somi
{

namespace document
{

// this class is representing document
class Document
{
public:
    /// constructor
    Document(Meta meta) : m_meta(meta)
    {
    }

    Document(Meta meta, std::shared_ptr<const Data> data) : m_meta(meta), m_data(data)
    {
    }

    /** get the document meta information record
     * @return Meta information record
     */
    const Meta& meta() const
    {
        return m_meta;
    }

    /** get the document content data record
     * @return document data record
     */
    std::shared_ptr<const Data> data() const
    {
        return m_data;
    }

    /** get the document content size in bytes
     * @return size
     */
    unsigned long long size() const
    {
        return m_data ? m_data->size() : 0;
    }

protected:
    /// the document meta data
    Meta m_meta;

    /// the document data
    std::shared_ptr<const Data> m_data;
};

}
}
#endif