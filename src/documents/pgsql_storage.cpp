/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: documents/pgsql_storage.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: implementation of the postgresql based document storage
 *
 */

#include <dcmtk/dcmdata/dcerror.h>
#include <somi/documents/pgsql_storage.h>
#include <somi/error.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/data/pgsql.h>
#include <somi/documents/content_type.h>
#include <somi/documents/meta.h>
#include <somi/documents/storage.h>
#include <exception>
#include <memory>
#include <string>

#include "error.h"
#include <pqxx/connection.hxx>
#include <pqxx/except.hxx>
#include <pqxx/isolation.hxx>
#include <pqxx/params.hxx>
#include <pqxx/prepared_statement.hxx>
#include <pqxx/result.hxx>
#include <pqxx/strconv.hxx>
#include <pqxx/transaction.hxx>
#include <pqxx/zview.hxx>

namespace somi
{

namespace document
{

// can throw exception !
PgSQLStorage::PgSQLStorage(SomiPgSQLConnectionPool& pool, std::string con_params) : m_pool(pool), m_con_params(con_params)
{
}

std::unique_ptr<SomiPgSQLConnectionLocker> PgSQLStorage::getConnection()
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc = m_pool.getConnection(m_con_params);

    if (sc)
    {
        if (!(**sc).hasProperty("document_storage_sql_prepared"))
        {
            (***sc).prepare("get_document",
                "select extract(epoch from created at time zone 'utc') as created, extract(epoch from updated at time zone 'utc') as updated, urn, content_type, url from document where urn=$1");
            (***sc).prepare(
                "put_document", "insert into document (created, urn, content_type, url) values (now(), $1, $2, $3)");
            (***sc).prepare("update_document", "update document set (updated) = (select now()) where urn=$1");
            (***sc).prepare("delete_document", "delete from document where urn=$1");

            (**sc).setProperty("document_storage_sql_prepared", "yes");
        }
    }

    return sc;
}

OFCondition PgSQLStorage::getDocumentMeta(std::string urn, Meta& meta)
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        pqxx::read_transaction rxn(***sc);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_document" }, pqxx::params{ urn });

        if (!r.size())
            return EC_ItemNotFound;

        const auto& rec = r.begin();

        int64_t created = static_cast<int64_t>(rec.at(0).as<double>());
        int64_t updated;
        if (!rec.at(1).is_null())
        {
            updated = static_cast<int64_t>(rec.at(1).as<double>());
        }
        else
        {
            updated = created;
        }

        meta = Meta(urn, created, updated, rec.at(4).as<std::string>(), rec.at(3).as<std::string>());
    }
    catch (const pqxx::broken_connection& e)
    {
        if (sc)
            (**sc).close();

        return makeOFCondition(
            OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (std::string("Broken connection ") + e.what()).c_str());
    }
    catch (const pqxx::failure& e)
    {
        // concatenate what() and query()
        std::string query;

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            query = ", " + s->query();
        }
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (e.what() + query).c_str());
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return EC_Normal;
}

OFCondition PgSQLStorage::putDocumentMeta(const Meta& meta)
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();
        pqxx::work txn(***sc);
        txn.exec(pqxx::prepped{ "put_document" }, pqxx::params{ meta.urn(), meta.content_type().mime_type(), meta.url() });
        txn.commit();
    }
    catch (const pqxx::broken_connection& e)
    {
        if (sc)
            (**sc).close();

        return makeOFCondition(
            OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (std::string("Broken connection ") + e.what()).c_str());
    }
    catch (const pqxx::failure& e)
    {
        // concatenate what() and query()

        std::string query;

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            query = ", " + s->query();
        }
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (e.what() + query).c_str());
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return EC_Normal;
}

OFCondition PgSQLStorage::updateDocumentMeta(const Meta& meta)
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();
        pqxx::work txn(***sc);
        txn.exec(pqxx::prepped{ "update_document" }, pqxx::params{ meta.urn() });
        txn.commit();
    }
    catch (const pqxx::broken_connection& e)
    {
        if (sc)
            (**sc).close();

        return makeOFCondition(
            OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (std::string("Broken connection ") + e.what()).c_str());
    }
    catch (const pqxx::failure& e)
    {
        // concatenate what() and query()

        std::string query;

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            query = ", " + s->query();
        }
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (e.what() + query).c_str());
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return EC_Normal;
}

OFCondition PgSQLStorage::removeDocumentMeta(const Meta& meta)
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc;
    try
    {
        sc = getConnection();
        pqxx::work txn(***sc);
        txn.exec(pqxx::prepped{ "delete_document" }, pqxx::params{ meta.urn() });
        txn.commit();
    }
    catch (const pqxx::broken_connection& e)
    {
        if (sc)
            (**sc).close();

        return makeOFCondition(
            OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (std::string("Broken connection ") + e.what()).c_str());
    }
    catch (const pqxx::failure& e)
    {
        // concatenate what() and query()

        std::string query;

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            query = ", " + s->query();
        }
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, (e.what() + query).c_str());
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return EC_Normal;
}

OFCondition PgSQLStorage::putDocument(Meta& meta, std::shared_ptr<const Document>& document)
{
    OFCondition cond = putDocumentMeta(meta);
    if (cond.bad())
        return cond;
    return Storage::putDocument(meta, document);
}

OFCondition PgSQLStorage::updateDocument(Meta& meta, std::shared_ptr<const Document>& document)
{
    OFCondition cond = updateDocumentMeta(meta);
    if (cond.bad())
        return cond;
    return Storage::updateDocument(meta, document);
}

OFCondition PgSQLStorage::removeDocument(const Meta& meta)
{
    OFCondition cond = removeDocumentMeta(meta);
    if (cond.bad())
        return cond;
    return Storage::removeDocument(meta);
}

}
}