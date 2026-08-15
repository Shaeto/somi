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