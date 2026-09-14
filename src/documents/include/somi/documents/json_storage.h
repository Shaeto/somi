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

#ifndef NSSOMI_DOCUMENTS_JSON_OBJECT_STORAGE_H
#define NSSOMI_DOCUMENTS_JSON_OBJECT_STORAGE_H

#include <somi/documents/storage.h>
#include <json/value.h>

namespace somi
{

namespace document
{

// JSON document storage
class JSONObjectStorage : public Storage
{
public:
    /// constructor
    JSONObjectStorage(Json::Value& json);

    /// read/only constructor
    JSONObjectStorage(const Json::Value& json);

    /** get the document meta from storage
     * @param urn - input, string, the document URN
     * @param meta - output, string, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition getDocumentMeta(std::string urn, Meta& meta) override;

    /** get a document meta from storage (json node can contain only single document)
     * @param meta - output, string, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition getDocumentMeta(Meta& meta);

    /** get document, supports json path
     * @param meta    - input, the document meta data
     * @param out     - output, smart pointer to document
     * @return EC_Normal or error status
     */
    OFCondition getDocument(const Meta& meta, std::shared_ptr<const Document>& document) override;

    /** put document
     * @param meta input/output the document meta data
     * @param doc input, smart pointer to document
     * @return EC_Normal or error status
     */
    OFCondition putDocument(Meta& meta, std::shared_ptr<const Document>& document) override;

protected:
private:
    /// pointer to the json node
    Json::Value* m_json;

    /// access mode
    bool m_readonly;
};

}
}
#endif