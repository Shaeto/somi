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

#ifndef NSSOMI_DOCUMENTS_REGISTRY_H
#define NSSOMI_DOCUMENTS_REGISTRY_H

#include <somi/documents/storage.h>
#include <somi/documents/document.h>

#include <memory>
#include <vector>
#include <istream>

namespace somi
{

namespace document
{

// the document registry
class Registry
{
public:
    /** make the document urn
     * @param base_urn - input, string, prefix of the document urn (see urn.h)
     * @param id       - input, string, the document (local) identifier
     * @return string containing a full urn
     */
    std::string makeDocumentURN(std::string_view base_urn, std::string_view id) const;

    /** get stream to access the document content
     * @param storage - input, interface to the document storage
     * @param urn     - input, string, the document URN
     * @param out     - output, stream for the document data
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocumentStream(Storage& storage, std::string urn, std::unique_ptr<std::istream>& out);

    /** get stream to access the document content
     * @param storage - input, interface to the document storage
     * @param meta    - input, the document meta
     * @param out     - output, stream for the document data
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocumentStream(Storage& storage, const Meta& meta, std::unique_ptr<std::istream>& out);

    /** get document
     * @param storage - input, interface to the document storage
     * @param urn     - input, string, the document URN
     * @param out     - output, smart pointer to document
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocument(Storage& storage, std::string urn, std::shared_ptr<const Document>& document);

    /** get document by meta
     * @param storage - input, interface to the document storage
     * @param meta    - input, the document meta
     * @param out     - output, smart pointer to document
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocument(Storage& storage, const Meta& meta, std::shared_ptr<const Document>& document);

    /** put document by meta
     * @param storage - input, interface to the document storage
     * @param doc     - input, smart pointer to document
     * @return EC_Normal or error status
     */
    virtual OFCondition putDocument(Storage& storage, Meta& meta, std::shared_ptr<const Document> doc);

    /** put document by meta
     * @param storage - input, interface to the document storage
     * @param doc     - input, smart pointer to document
     * @return EC_Normal or error status
     */
    virtual OFCondition updateDocument(Storage& storage, Meta& meta, std::shared_ptr<const Document> doc);

    /** remove document by meta
     * @param storage - input, interface to the document storage
     * @return EC_Normal or error status
     */
    virtual OFCondition removeDocument(Storage& storage, const std::string& urn);


    /** destructor
     */
    virtual ~Registry()
    {
    }

protected:
    /** RFC 8141 does not allow unicode etc characters
     * this function encodes (using uri escaping) identifer
     * allowed plain characters are "A-Za-z0-9-._~"
     * @param id - input, string
     * @return string
     */
    std::string encodeDocumentIdentifier(std::string_view id) const;

private:
};

}
}
#endif