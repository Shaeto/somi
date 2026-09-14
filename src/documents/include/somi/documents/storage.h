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

#ifndef NSSOMI_DOCUMENTS_STORAGE_H
#define NSSOMI_DOCUMENTS_STORAGE_H

#include <dcmtk/ofstd/ofcond.h>
#include <memory>
#include <string>

#include <somi/documents/document.h>
#include <somi/documents/meta.h>

namespace somi
{

namespace document
{

// general interface providing access to the documents storage
class Storage
{
public:
    /** make the document file base url
     * @param base_path - input, string, base path
     * @param id        - input, string, the document (local) identifier
     * @return string containing a full urn
     */
    std::string makeDocumentFileURL(std::string base_path, std::string id, std::string ext) const;

    /** get the document url from storage
     * @param urn - input, string, the document URN
     * @param url - output, string, the document URL
     * @return EC_Normal or error status
     */
    OFCondition getDocumentUrl(std::string urn, std::string& url);

    /** get the document meta information from storage
     * @param urn - input, string, the document URN
     * @param meta - output, the document meta information
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocumentMeta(std::string urn, Meta& meta);

    /** get stream to access the document content
     * @param urn     - input, string, the document URN
     * @param out     - output, stream for the document data
     * @return EC_Normal or error status
     */
    OFCondition getDocumentStream(std::string urn, std::unique_ptr<std::istream>& out);

    /** get stream to access the document content
     * @param meta    - input, the document meta data
     * @param out     - output, stream for the document data
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocumentStream(const Meta& meta, std::unique_ptr<std::istream>& out);

    /** get document
     * @param urn input, string, the document URN
     * @param doc output, smart pointer to document
     * @return EC_Normal or error status
     */
    OFCondition getDocument(std::string urn, std::shared_ptr<const Document>& document);

    /** get document
     * @param meta input, the document meta data
     * @param doc output, smart pointer to document
     * @return EC_Normal or error status
     */
    virtual OFCondition getDocument(const Meta& meta, std::shared_ptr<const Document>& document);

    /** put document
     * @param doc input, smart pointer to document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    virtual OFCondition putDocument(Meta& meta, std::shared_ptr<const Document>& document);

    /** update document
     * @param doc input, smart pointer to document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    virtual OFCondition updateDocument(Meta& meta, std::shared_ptr<const Document>& document)
    {
        return Storage::putDocument(meta, document);
    }

    /** remove document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    virtual OFCondition removeDocument(const Meta& meta);

    /** destructor
     */
    virtual ~Storage()
    {
    }

protected:
private:
};

}
}
#endif