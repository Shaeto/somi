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

#ifndef NSSOMI_DOCUMENTS_PGSQL_STORAGE_H
#define NSSOMI_DOCUMENTS_PGSQL_STORAGE_H

#include <somi/documents/storage.h>
#include <somi/data/pgsql.h>

namespace somi
{

namespace document
{

// pgsql documents storage
class PgSQLStorage : public Storage
{
public:
    /// constructor, pgsql document storage requires a connection pool
    PgSQLStorage(SomiPgSQLConnectionPool& pool);

    /** get the document url from storage
     * @param urn - input, string, the document URN
     * @param meta - output, string, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition getDocumentMeta(std::string urn, Meta& meta) override;

    /** put document
     * @param doc input, smart pointer to document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    OFCondition putDocument(Meta& meta, std::shared_ptr<const Document>& document) override;

    /** update document
     * @param doc input, smart pointer to document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    OFCondition updateDocument(Meta& meta, std::shared_ptr<const Document>& document) override;

    /** remove document
     * @param meta input/output the document meta data
     * @return EC_Normal or error status
     */
    OFCondition removeDocument(const Meta& meta) override;

private:
    /// pointer to the postgresql connections pool
    SomiPgSQLConnectionPool& m_pool;

    /** request new connection and prepare necessary statements
     * can throw exceptions
     * @return a temporary connection locker
     */
    std::unique_ptr<SomiPgSQLConnectionLocker> getConnection();

    /** put the document meta information to storage
     * @param meta - input, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition putDocumentMeta(const Meta& meta);

    /** update the document meta information to storage
     * @param meta - input, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition updateDocumentMeta(const Meta& meta);

    /** remove the document meta information to storage
     * @param meta - input, the document meta information
     * @return EC_Normal or error status
     */
    OFCondition removeDocumentMeta(const Meta& meta);
};

}
}
#endif