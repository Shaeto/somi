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
    PgSQLStorage(SomiPgSQLConnectionPool& pool, std::string con_params);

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

    /// connection string parameters
    std::string m_con_params;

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