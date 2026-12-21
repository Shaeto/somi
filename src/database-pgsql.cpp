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

#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/dcmdata/dcvrdt.h>
#include <dcmtk/dcmdata/dcvrda.h>
#include <dcmtk/dcmdata/dcvrtm.h>
#include <dcmtk/ofstd/ofchrenc.h>
#include <dcmtk/dcmnet/cond.h>
#include <somi/config.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofdate.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/oftime.h>
#include <dcmtk/ofstd/ofvector.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <utf8/core.h>
#include <utf8/unchecked.h>
#include <somi/data/pgsql.h>
#include <somi/database.h>
#include <somi/dsi.h>
#include <somi/intldsi.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/storagebase.h>
#include <somi/utils/list.h>
#include <pqxx/pqxx>
#include <string>
#include <cstring>
#include <exception>
#include <unordered_set>
#include <iterator>
#include <list>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <pqxx/connection.hxx>
#include <pqxx/except.hxx>
#include <pqxx/field.hxx>
#include <pqxx/isolation.hxx>
#include <pqxx/params.hxx>
#include <pqxx/prepared_statement.hxx>
#include <pqxx/result.hxx>
#include <pqxx/row.hxx>
#include <pqxx/strconv.hxx>
#include <pqxx/transaction.hxx>
#include <pqxx/zview.hxx>

#ifdef HAVE_OPTIONAL
#include <optional>
#elif HAVE_EXP_OPTIONAL
#include <experimental/optional>

namespace std
{
using namespace experimental;
}
#else
#error we require support for std::optional or std::experimental::optional
#endif

#include <somi/database-pgsql.h>
#include <somi/utils/strutil.h>
#include <somi/utils/utils.h>
#include <somi/dcmquery.h>

using namespace std::literals;

SomiDatabasePgSQL::SomiDatabasePgSQL(const std::string& storageName, SomiPgSQLConnectionPool& pool, std::string con_params)
: SomiDatabase(storageName)
, m_storageId(-1)
, m_con_pool(pool)
, m_con_params(std::move(con_params))
{
}

SomiDatabasePgSQL::~SomiDatabasePgSQL()
{
}

bool SomiDatabasePgSQL::open(bool can_create)
{
    m_is_db_opened = true;

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(can_create, **sc);
        if (storage_id <= 0)
        {
            _somiLOG_ERR("FAILED to get storage!");
            m_is_db_opened = false;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        m_is_db_opened = false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());
        m_is_db_opened = false;
    }

    if (m_is_db_opened)
    {
        dumpCFindFields();
    }

    return m_is_db_opened;
}

bool SomiDatabasePgSQL::remove()
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(false, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            _somiVLOG_WARN("PSQL Storage delete for '%s', %" PRIi64 " has beed started", m_storageName.c_str(), storage_id);

            pqxx::result r = txn.exec(pqxx::prepped{ "delete_storage" }, pqxx::params{ storage_id });
            txn.commit();

            _somiVLOG_WARN("PSQL Storage delete for '%s', %" PRIi64 " has been finished", m_storageName.c_str(), storage_id);
        }
        else
        {
            _somiVLOG_ERR("Storage table do not have record for '%s'", m_storageName.c_str());
            return false;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());
        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::isDbConnected([[maybe_unused]] bool waitDb)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;
    try
    {
        sc = getConnection();
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_WARN("[%s]", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

std::unique_ptr<SomiPgSQLConnectionLocker> SomiDatabasePgSQL::getConnection()
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc = m_con_pool.getConnection(m_con_params);

    if (sc)
    {
        if (!(**sc).hasProperty("dicom_storage_sql_prepared"))
        {
            (***sc).prepare("get_storage", "select recid from storage where name=$1");
            (***sc).prepare("insert_storage",
                "INSERT INTO storage (created, updated, name, type, description) VALUES ($1, $2, $3, $4, $5) ON CONFLICT ON CONSTRAINT pkx_storage DO UPDATE SET updated=$2 RETURNING recid");
            (***sc).prepare("delete_storage", "DELETE FROM storage WHERE recid=$1");

            (***sc).prepare("get_patient", "select recid from patient where fk_storage=$1 and uid=$2");
            (***sc).prepare("insert_patient",
                "INSERT INTO patient (created, updated, fk_storage, name, id, id_issuer, birth_date, birth_time, sex, medical_alerts, ethnic_group, military_rank, other_names, other_ids, phone_numbers, address, comments, uid) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18) ON CONFLICT ON CONSTRAINT pkx_patient DO UPDATE SET updated=$2 RETURNING recid");
            (***sc).prepare("update_patient",
                "UPDATE patient SET (updated, uid, name, id, id_issuer, birth_date, birth_time, sex, medical_alerts, ethnic_group, military_rank, other_names, other_ids, phone_numbers, address, comments) = ($2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17) WHERE recid=$1");

            (***sc).prepare("find_study",
                "select s.recid from study s, patient p, storage r where r.recid=$1 and s.uid=$2 and p.fk_storage=r.recid and s.fk_patient=p.recid");
            (***sc).prepare("get_study",
                "select study.recid, patient.recid from study, patient where study.uid=$2 and patient.fk_storage=$1 and study.fk_patient=patient.recid");
            (***sc).prepare("insert_study",
                "INSERT INTO study (created, updated, fk_patient, uid, study_date, study_time, accession_number, study_id, refphysname, description, patient_age, patient_size, patient_weight, occupation, patient_state, pregnancy_status, priority, completed, is_onhold, routed, commited, source_ae, source_host, local_ae, local_host, local_port) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18, $19, $20, $21, $22, $23, $24, $25, $26) ON CONFLICT ON CONSTRAINT pkx_study DO UPDATE SET updated=$2 RETURNING recid");
            (***sc).prepare("update_study",
                "UPDATE study SET (updated, fk_patient, study_date, study_time, accession_number, study_id, refphysname, description, patient_age, patient_size, patient_weight, occupation, patient_state, pregnancy_status, completed, is_onhold, routed, commited) = ($2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18, $19) WHERE recid=$1");
            (***sc).prepare("get_study_size",
                "select count(o.recid), sum(o.dicom_size), sum(o.other_size) from object o, series se, study s, patient p, storage r where r.recid=$1 and s.uid=$2 and p.fk_storage=r.recid and s.fk_patient=p.recid and se.fk_study=s.recid and o.fk_series=se.recid");

            (***sc).prepare("search_series",
                "select series.recid, study.uid from series, study, patient where patient.fk_storage=$2 and study.uid=$1 and study.fk_patient=patient.recid and series.fk_study=study.recid");
            (***sc).prepare(
                "get_series_fob", "select o.recid, o.uid from object o where o.fk_series=$1 order by o.recid limit 1");
            (***sc).prepare("get_series", "SELECT recid FROM series WHERE fk_study=$1 and uid=$2");
            (***sc).prepare("insert_series",
                "INSERT INTO series (fk_study, uid, modality, number, institution, station) VALUES ($1, $2, $3, $4, $5, $6) ON CONFLICT ON CONSTRAINT pkx_series DO UPDATE SET number=$4 RETURNING recid");
            (***sc).prepare(
                "update_series_meta", "UPDATE series SET (dicom_size, other_size, num_images) = ($2, $3, $4) WHERE recid=$1");

            // prepare statement for object selection
            (***sc).prepare("search_object",
                "select object.recid, study.uid from object, series, study, patient where object.uid=$1 and patient.fk_storage=$2 and study.fk_patient=patient.recid and series.fk_study=study.recid and object.fk_series=series.recid");
            (***sc).prepare("insert_object",
                "insert into object (fk_series, uid, dicom_size, other_size) values ($1, $2, $3, $4) ON CONFLICT ON CONSTRAINT pkx_object DO UPDATE SET dicom_size=$3 RETURNING recid");
            (***sc).prepare("get_object", "select recid from object where fk_series=$1 and uid=$2");
            (***sc).prepare("delete_object", "delete from object where recid=$1");

            (***sc).prepare("get_study_route", "select recid from route where fk_study=$1 and path_uid=$2");
            (***sc).prepare("insert_study_route",
                "INSERT INTO route (created, updated, fk_study, path_uid, caller, callee, type, priority, finished, status, bytes_sent, time_sent, objects_sent) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13) ON CONFLICT ON CONSTRAINT pkx_route DO UPDATE SET updated=$2 RETURNING recid");
            (***sc).prepare("update_study_route",
                "UPDATE route SET (created, updated, finished, status, bytes_sent, time_sent, objects_sent) = ($2, $3, $4, $5, $6, $7, $8) WHERE recid=$1");

            (***sc).prepare("update_study_routed", "update study set routed=$2 where recid=$1");

            (***sc).prepare("get_workitem", "SELECT recid FROM worklist WHERE fk_storage=$1 AND uid=$2");
            (***sc).prepare("insert_workitem",
                "INSERT INTO worklist (created, updated, fk_storage, uid, pat_name, pat_id, pat_birth_date, pat_birth_time, study_uid, accession_number, ref_phys, req_phys, req_proc_descr, sps_station_ae, sps_station_name, sps_perf_phys, sps_id, sps_descr, sps_start_date, sps_start_time, sps_start, sps_status, modality) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18, $19, $20, $21, $22, $23) ON CONFLICT ON CONSTRAINT pkx_workitem DO UPDATE SET updated=$2 RETURNING recid");
            (***sc).prepare("update_workitem",
                "UPDATE worklist SET (updated, pat_name, pat_id, pat_birth_date, pat_birth_time, study_uid, accession_number, ref_phys, req_phys, req_proc_descr, sps_station_ae, sps_station_name, sps_perf_phys, sps_id, sps_descr, sps_start_date, sps_start_time, sps_start, sps_status, modality) = ($2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18, $19, $20, $21) WHERE recid=$1");

            (**sc).setProperty("dicom_storage_sql_prepared", "yes");
        }

        if (!(**sc).hasProperty("hl7_sql_prepared"))
        {
            (***sc).prepare("insert_hl7_message",
                "INSERT INTO hl7_messages (created, updated, fk_storage, uid, msg_id, msg_type, msg_size, message, meta) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9) RETURNING recid");
            (***sc).prepare("get_hl7_file_path_by_uid", "SELECT meta->'meta'->>'hl7FilePath' FROM hl7_messages WHERE uid=$1");
            (***sc).prepare(
                "get_hl7_metadata_file_path_by_uid", "SELECT meta->'meta'->>'hl7MetaFilePath' FROM hl7_messages WHERE uid=$1");
            (***sc).prepare("get_hl7_metadata_by_uid", "SELECT meta FROM hl7_messages WHERE uid=$1");
            (***sc).prepare("delete_hl7_by_uid", "DELETE FROM hl7_messages WHERE uid  = $1");
            (***sc).prepare("update_hl7_by_uid",
                "UPDATE hl7_messages SET updated = $1, message = $2, meta = jsonb_set(meta, '{meta,characterSet}', to_jsonb($4::text), true) WHERE uid = $3");
            (**sc).setProperty("hl7_sql_prepared", "yes");
        }
    }

    return sc;
}

void SomiDatabasePgSQL::checkConnections()
{
    // it is obsolete
}

#define get_tag_str(sr_, n_, g, e)   \
    if (obj.find(0x##g##e, tag_str)) \
    {                                \
        sr_.setValue(n_, tag_str);   \
    }
#define get_tag_date(sr_, n_, g, e)                                                              \
    if (obj.find(0x##g##e, tag_str) && DcmDate::getOFDateFromString(tag_str, dicom_date).good()) \
    {                                                                                            \
        sr_.setValue(n_, dicom_date);                                                            \
        dicom_date_valid = true;                                                                 \
    }                                                                                            \
    else                                                                                         \
    {                                                                                            \
        dicom_date_valid = false;                                                                \
    }
#define get_tag_time(sr_, n_, g, e)                                                              \
    if (obj.find(0x##g##e, tag_str) && DcmTime::getOFTimeFromString(tag_str, dicom_time).good()) \
    {                                                                                            \
        sr_.setValue(n_, dicom_time);                                                            \
        dicom_time_valid = true;                                                                 \
    }                                                                                            \
    else                                                                                         \
    {                                                                                            \
        dicom_time_valid = false;                                                                \
    }
#define get_tag_int(sr_, n_, g, e)     \
    if (obj.findis(0x##g##e, tag_int)) \
    {                                  \
        sr_.setValue(n_, tag_int);     \
    }
#define _get_tag_str(objptr_, sr_, n_, g, e) \
    if (objptr_->find(0x##g##e, tag_str))    \
    {                                        \
        sr_.setValue(n_, tag_str);           \
    }
#define _get_tag_date(objptr_, sr_, n_, g, e)                                                         \
    if (objptr_->find(0x##g##e, tag_str) && DcmDate::getOFDateFromString(tag_str, dicom_date).good()) \
    {                                                                                                 \
        sr_.setValue(n_, dicom_date);                                                                 \
        dicom_date_valid = true;                                                                      \
    }                                                                                                 \
    else                                                                                              \
    {                                                                                                 \
        dicom_date_valid = false;                                                                     \
    }
#define _get_tag_time(objptr_, sr_, n_, g, e)                                                         \
    if (objptr_->find(0x##g##e, tag_str) && DcmTime::getOFTimeFromString(tag_str, dicom_time).good()) \
    {                                                                                                 \
        sr_.setValue(n_, dicom_time);                                                                 \
        dicom_time_valid = true;                                                                      \
    }                                                                                                 \
    else                                                                                              \
    {                                                                                                 \
        dicom_time_valid = false;                                                                     \
    }
#define _get_tag_int(objptr_, sr_, n_, g, e) \
    if (objptr_->findis(0x##g##e, tag_int))  \
    {                                        \
        sr_.setValue(n_, tag_int);           \
    }

inline static std::string _smart_sql_esc(pqxx::connection_base& conn, std::string val)
{
    char* begin = const_cast<char*>(val.c_str());
    char* end = const_cast<char*>((val.c_str() + val.length()));
    std::string res;
    res.reserve(val.length());

    while (begin < end)
    {
        uint32_t u = utf8::unchecked::next(begin);

        if (u == '\\')
        {
            utf8::unchecked::append(u, std::back_inserter(res));
        }
        utf8::unchecked::append(u, std::back_inserter(res));
    }

    return conn.esc(res);
}

[[maybe_unused]] static inline std::string _sql_safe_value(pqxx::connection_base& conn, std::string val, bool uppercase = false)
{
    std::string ret;

    if (val.length())
    {
        if (uppercase)
            ret.append("upper(", 6);
        ret.append("E'", 2);
        ret.append(_smart_sql_esc(conn, val));
        ret.append("'", 1);
        if (uppercase)
            ret.append(")", 1);
    }
    else
        ret.append("''", 2);

    return ret;
}

static inline std::string _sql_safe_value([[maybe_unused]] pqxx::connection_base& conn, const OFDate& val)
{
    std::string ret;

    if (val.isValid())
    {
        std::string dateStr;

        if (val.getISOFormattedDate(dateStr))
        {
            ret = "E'";
            ret += dateStr;
            ret += "'";
        }
    }

    if (!ret.length())
        return "NULL";

    return ret;
}

static inline std::string _sql_safe_value([[maybe_unused]] pqxx::connection_base& conn, const OFTime& val)
{
    std::string ret;

    if (val.isValid())
    {
        std::string dateStr;

        if (val.getISOFormattedTime(dateStr))
        {
            ret = "E'";
            ret += dateStr.c_str();
            ret += "'";
        }
    }

    if (!ret.length())
        return "NULL";

    return ret;
}

[[maybe_unused]] static inline std::string _sql_safe_value([[maybe_unused]] pqxx::connection_base& conn, const OFDateTime& val)
{
    std::string ret;

    if (val.isValid())
    {
        std::string dateStr;

        if (val.getISOFormattedDateTime(dateStr))
        {
            ret = "E'";
            ret += dateStr.c_str();
            ret += "'";
        }
    }

    if (!ret.length())
        return "NULL";

    return ret;
}

static inline std::string _sql_safe_value([[maybe_unused]] pqxx::connection_base& conn, bool val)
{
    return val ? "true" : "false";
}

static inline std::optional<std::string> _dsi_to_string(
    const somi::dsi::node& obj, uint32_t tag, std::string_view def_value = std::string_view{}, bool* is_valid = nullptr)
{
    std::string tag_str;

    if (obj.find(tag, tag_str))
    {
        if (is_valid)
            *is_valid = true;
        return tag_str;
    }
    if (is_valid)
        *is_valid = false;

    if (def_value.data())
        return std::string(def_value);

    return std::nullopt;
}

[[maybe_unused]] static inline std::optional<std::string> _dsi_to_string(const somi::dsi::node& obj,
    std::string_view name,
    std::string_view def_value = std::string_view{},
    bool* is_valid = nullptr)
{
    std::string tag_str;

    if (obj.find(name, tag_str))
    {
        if (is_valid)
            *is_valid = true;
        return tag_str;
    }
    if (is_valid)
        *is_valid = false;

    if (def_value.data())
        return std::string(def_value);

    return std::nullopt;
}

static inline std::optional<int> _dsi_to_int(
    const somi::dsi::node& obj, uint32_t tag, std::optional<int> def_value = std::nullopt, bool* is_valid = nullptr)
{
    int i;

    if (obj.findis(tag, i))
    {
        if (is_valid)
            *is_valid = true;
        return i;
    }
    if (is_valid)
        *is_valid = false;

    return def_value;
}

[[maybe_unused]] static inline std::optional<int> _dsi_to_int(
    const somi::dsi::node& obj, std::string_view name, std::optional<int> def_value = std::nullopt, bool* is_valid = nullptr)
{
    int i;

    if (obj.findis(name, i))
    {
        if (is_valid)
            *is_valid = true;
        return i;
    }
    if (is_valid)
        *is_valid = false;

    return def_value;
}

static inline std::optional<std::string> _dsi_to_strdate(
    const somi::dsi::node& obj, uint32_t tag, std::string_view def_value = std::string_view{}, bool* is_valid = nullptr)
{
    std::string tag_str;
    OFDate dicom_date;

    if (obj.find(tag, tag_str) && DcmDate::getOFDateFromString(tag_str, dicom_date).good())
    {
        dicom_date.getISOFormattedDate(tag_str);
        if (is_valid)
            *is_valid = true;
        return tag_str;
    }

    if (is_valid)
        *is_valid = false;

    if (def_value.data())
        return std::string(def_value);

    return std::nullopt;
}

static inline std::optional<std::string> _dsi_to_strtime(
    const somi::dsi::node& obj, uint32_t tag, std::string_view def_value = std::string_view{}, bool* is_valid = nullptr)
{
    std::string tag_str;
    OFTime dicom_time;

    if (obj.find(tag, tag_str) && DcmTime::getOFTimeFromString(tag_str, dicom_time).good())
    {
        dicom_time.getISOFormattedTime(tag_str);
        if (is_valid)
            *is_valid = true;
        return tag_str;
    }

    if (is_valid)
        *is_valid = false;

    if (def_value.data())
        return std::string(def_value);

    return std::nullopt;
}

[[maybe_unused]] static inline std::optional<std::string> _dsi_to_strdatetime(
    const somi::dsi::node& obj, uint32_t tag, std::string_view def_value = std::string_view{}, bool* is_valid = nullptr)
{
    std::string tag_str;
    OFDateTime dicom_dt;

    if (obj.find(tag, tag_str) && DcmDateTime::getOFDateTimeFromString(tag_str, dicom_dt).good())
    {
        dicom_dt.getISOFormattedDateTime(tag_str);
        if (is_valid)
            *is_valid = true;
    }
    if (is_valid)
        *is_valid = false;

    if (def_value.data())
        return std::string(def_value);

    return std::nullopt;
}

int64_t SomiDatabasePgSQL::getStorage(bool can_create, SomiSharedPGSQLConnection& db)
{
    if (m_storageId > 0)
        return m_storageId;

    int64_t id = -1;

    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_storage" }, pqxx::params{ m_storageName });
        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
    {
        m_storageId = id;
        return id;
    }

    if (!can_create)
        return 0;

    {
        uint64_t tNow = getTimeMilliseconds();

        std::string created, updated;
        std::optional<std::string> description;

        created = updated = timestampWithZone(tNow);

        pqxx::work txn(*db);

        pqxx::result r = txn.exec(pqxx::prepped{ "insert_storage" },
            pqxx::params{
                created,        // created
                updated,        // updated
                m_storageName,  // name
                "DSI",          // type
                description     // description
            });

        txn.commit();

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }

        if (id < 0)
        {
            _somiVLOG_ERR("Failed to create storage '%s' rec", m_storageName.c_str());
        }
    }

    m_storageId = id;

    return m_storageId;
}


int64_t SomiDatabasePgSQL::updatePatient(SomiSharedPGSQLConnection& db, int64_t patient_id, const somi::dsi::node& obj)
{
    std::string uid, patid, patname;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = SomiDatabase::normalizeName(patname, " \t^", "^");
    patid = SomiDatabase::normalizeName(patid);

    uid = patid + "." + patname;
    OFStandard::toUpper(uid);

    pqxx::work txn(*db);

    txn.exec(pqxx::prepped{ "update_patient" },
        pqxx::params{
            patient_id,                                // recid
            timestampWithZone(getTimeMilliseconds()),  // updated
            uid,                                       // uid
            patname,                                   // name
            patid,                                     // id
            _dsi_to_string(obj, 0x00100021),           // id_issuer
            _dsi_to_strdate(obj, 0x00100030),          // birth_date
            _dsi_to_strtime(obj, 0x00100032),          // birth_time
            _dsi_to_string(obj, 0x00100040),           // sex
            _dsi_to_string(obj, 0x00102000),           // medical_alerts
            _dsi_to_string(obj, 0x00102160),           // ethnic_group
            _dsi_to_string(obj, 0x00101080),           // military_rank
            _dsi_to_string(obj, 0x00101001),           // other_names
            _dsi_to_string(obj, 0x00101000),           // other_ids
            _dsi_to_string(obj, 0x00102154),           // phone_numbers
            _dsi_to_string(obj, 0x00101040),           // address
            _dsi_to_string(obj, 0x00104000)            // comments
        });

    txn.commit();

    return patient_id;
}

int64_t SomiDatabasePgSQL::getPatient(
    bool can_create, SomiSharedPGSQLConnection& db, int64_t storage_id, const somi::dsi::node& obj)
{
    int64_t id = -1;

    std::string uid, patid, patname;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = SomiDatabase::normalizeName(patname, " \t^", "^");
    patid = SomiDatabase::normalizeName(patid);

    uid = patid + "." + patname;
    OFStandard::toUpper(uid);

    if (1)
    {
        pqxx::read_transaction rxn(*db);

        //    _somiVLOG_DEBUG("Fetching patient %d %s %s", storage_id, patid.c_str(), patname.c_str());
        pqxx::result r = rxn.exec(pqxx::prepped{ "get_patient" }, pqxx::params{ storage_id, uid });

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    if (!can_create)
        return 0;

    pqxx::work txn(*db);

    if (id < 0)
    {
        uint64_t tNow = getTimeMilliseconds();

        std::string created, updated;
        created = updated = timestampWithZone(tNow);

        pqxx::result r2 = txn.exec(pqxx::prepped{ "insert_patient" },
            pqxx::params{
                created,                           // 01, created
                updated,                           // 02, updated
                storage_id,                        // 03, fk_storage
                patname,                           // 04, name
                patid,                             // 05, id
                _dsi_to_string(obj, 0x00100021),   // 06, id_issuer
                _dsi_to_strdate(obj, 0x00100030),  // 07, birth_date
                _dsi_to_strtime(obj, 0x00100032),  // 08, birth_time
                _dsi_to_string(obj, 0x00100040),   // 09, sex
                _dsi_to_string(obj, 0x00102000),   // 10, medical_alerts
                _dsi_to_string(obj, 0x00102160),   // 11, ethnic_group
                _dsi_to_string(obj, 0x00101080),   // 12, military_rank
                _dsi_to_string(obj, 0x00101001),   // 13, other_names
                _dsi_to_string(obj, 0x00101000),   // 14, other_ids
                _dsi_to_string(obj, 0x00102154),   // 15, phone_numbers
                _dsi_to_string(obj, 0x00101040),   // 16, address
                _dsi_to_string(obj, 0x00104000),   // 17, comments
                uid                                // 18, uid
            });

        txn.commit();
        if (r2.size())
        {
            id = r2.begin().at(0).as<int64_t>();
        }

        if (id < 0)
        {
            _somiVLOG_ERR("Failed to create patient '%s' rec", uid.c_str());
        }
    }

    return id;
}

int64_t SomiDatabasePgSQL::updateStudy(
    SomiSharedPGSQLConnection& db, int64_t study_record_id, int64_t patient_record_id, const somi::dsi::node& obj)
{
    _somiVLOG_INFO("updateStudy, study record id: %" PRId64, study_record_id);

    uint64_t time_updated = obj.findu64("modified"sv, 0);

    std::string updated = timestampWithZone(getTimeMilliseconds());
    std::optional<std::string> completed = std::nullopt;

    std::string tag_str;

    if (obj.find("status"sv, tag_str) && tag_str.starts_with("COMPLETE"))
    {
        if (time_updated > 0)
        {
            completed = timestampWithZone(time_updated);
        }
        else
        {
            completed = updated;
        }
    }

    pqxx::work txn(*db);
    txn.exec(pqxx::prepped{ "update_study" },
        pqxx::params{
            study_record_id,
            timestampWithZone(getTimeMilliseconds()),  // updated
            patient_record_id,                         // fk_patient
            _dsi_to_strdate(obj, 0x00080020),          // study_date
            _dsi_to_strtime(obj, 0x00080030),          // study_time
            _dsi_to_string(obj, 0x00080050),           // accession_number
            _dsi_to_string(obj, 0x00200010),           // study_id
            _dsi_to_string(obj, 0x00080090),           // refphysname
            _dsi_to_string(obj, 0x00081030),           // description
            _dsi_to_string(obj, 0x00101010),           // patient_age
            _dsi_to_string(obj, 0x00101020),           // patient_size
            _dsi_to_string(obj, 0x00101030),           // patient_weight
            _dsi_to_string(obj, 0x00102180),           // occupation
            _dsi_to_string(obj, 0x00380500),           // patient_state
            _dsi_to_int(obj, 0x001021C0, 4),           // pregnancy_status
            completed,                                 // completed
            obj.findi("onhold", 0) ? true : false,     // is on hold
            obj.findi("route_status", 0),              // routed
            obj.findi("commit_status", 0)              // commited
        });
    txn.commit();

    return study_record_id;
}

int64_t SomiDatabasePgSQL::getStudy(
    bool can_create, SomiSharedPGSQLConnection& db, int64_t storage_id, const somi::dsi::node& obj)
{
    int64_t id = -1;

    std::string study_uid;

    obj.find(0x0020000d, study_uid, "UNKNOWN");

    if (1)
    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_study" }, pqxx::params{ storage_id, study_uid });

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    if (!can_create)
        return 0;

    int64_t patient_id = getPatient(true, db, storage_id, obj);
    if (patient_id > 0)
    {
        pqxx::work txn(*db);

        uint64_t tNow = getTimeMilliseconds();

        std::string created, updated;

        created = updated = timestampWithZone(tNow);

        uint64_t time_created = obj.findu64("created"sv, 0), time_updated = obj.findu64("modified"sv, 0);

        if (time_created > 0)
        {
            created = timestampWithZone(time_created);

            if (time_updated > 0)
            {
                updated = timestampWithZone(time_updated);
            }
        }

        std::optional<std::string> completed = std::nullopt;

        std::string tag_str;
        if (obj.find("status"sv, tag_str) && tag_str.starts_with("COMPLETE"))
        {
            if (time_updated > 0)
            {
                completed = timestampWithZone(time_updated);
            }
            else
            {
                completed = updated;
            }
        }

        std::string caller, source_ae, source_host;
        if (obj.find("caller"sv, caller))
        {
            somi::net::Address address(caller);
            source_ae = address.path().toString();
            source_host = address.host().toString();
        }

        std::string callee, local_ae, local_host;
        int local_port = 0;
        if (obj.find("callee"sv, callee))
        {
            somi::net::Address address(callee);
            local_ae = address.path().toString();
            local_host = address.host().toString();
            local_port = address.port().tcp_port();
        }

        pqxx::result r2 = txn.exec(pqxx::prepped{ "insert_study" },
            pqxx::params{
                created,                                  // created
                updated,                                  // updated
                patient_id,                               // fk_patient
                study_uid,                                // uid
                _dsi_to_strdate(obj, 0x00080020),         // study_date
                _dsi_to_strtime(obj, 0x00080030),         // study_time
                _dsi_to_string(obj, 0x00080050),          // accession_number
                _dsi_to_string(obj, 0x00200010),          // study_id
                _dsi_to_string(obj, 0x00080090),          // refphysname
                _dsi_to_string(obj, 0x00081030),          // description
                _dsi_to_string(obj, 0x00101010),          // patient_age
                _dsi_to_string(obj, 0x00101020),          // patient_size
                _dsi_to_string(obj, 0x00101030),          // patient_weight
                _dsi_to_string(obj, 0x00102180),          // occupation
                _dsi_to_string(obj, 0x00380500),          // patient_state
                _dsi_to_int(obj, 0x001021C0, 4),          // pregnancy_status
                _dsi_to_string(obj, 0x0032000C),          // priority
                completed,                                // completed
                obj.findi("onhold"sv, 0) ? true : false,  // is_onhold
                obj.findi("route_status"sv, 0),           // routed
                obj.findi("commit_status"sv, 0),          // commited
                source_ae,                                // source_ae
                source_host,                              // source_host
                local_ae,                                 // local_ae
                local_host,                               // local_host
                local_port                                // local_port
            });

        txn.commit();

        if (r2.size())
        {
            id = r2.begin().at(0).as<int64_t>();
        }

        if (id < 0)
        {
            _somiVLOG_ERR("Failed to create study '%s' rec", study_uid.c_str());
        }
    }
    else
    {
        _somiVLOG_ERR("Failed to get/create patient for storage %" PRIi64 ", study '%s'", storage_id, study_uid.c_str());
    }

    return id;
}

int64_t SomiDatabasePgSQL::getStudyRoute(bool can_create,
    SomiSharedPGSQLConnection& db,
    int64_t study_id,
    [[maybe_unused]] const somi::dsi::node& obj,
    const SomiStorageRouteParams& route)
{
    int64_t id = -1;

    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_study_route" }, pqxx::params{ study_id, route.getUid() });

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    if (!can_create || !route.getCaller().defined() || !route.getCallee().defined())
        return 0;

    pqxx::work txn(*db);

    uint64_t tNow = getTimeMilliseconds();

    if (id < 0)
    {
        std::string created, updated;

        created = timestampWithZone(route.getStarted());
        updated = timestampWithZone(tNow);

        std::optional<std::string> finished, status;

        if (route.getCloseTime())
        {
            finished = timestampWithZone(route.getFinished());
        }

        if (route.getStatus().length())
        {
            status = route.getStatus();
        }

        pqxx::result r2 = txn.exec(pqxx::prepped{ "insert_study_route" },
            pqxx::params{
                created,                       // created
                updated,                       // updated
                study_id,                      // fk_study
                route.getUid(),                // path_uid
                route.getCaller().toString(),  // aet
                route.getCallee().toString(),  // aec
                route.getType(),               // type
                route.getPriority(),           // priority
                finished,                      // finished
                status,                        // status
                route.getBytesSent(),          // bytes_sent
                route.getTimeSpent(),          // time_sent
                route.getObjectsSent()         // objects_sent
            });

        txn.commit();
        if (r2.size())
        {
            id = r2.begin().at(0).as<int64_t>();
        }

        if (id < 0)
        {
            _somiVLOG_ERR(
                "Failed to create routing event '%lld, %s' rec", static_cast<long long>(study_id), route.getUid().c_str());
        }
    }
    else
    {
        std::string created, updated;

        created = timestampWithZone(route.getStarted());
        updated = timestampWithZone(tNow);

        std::optional<std::string> finished, status;

        if (route.getCloseTime())
        {
            finished = timestampWithZone(route.getFinished());
        }

        if (route.getStatus().length())
        {
            status = route.getStatus();
        }

        pqxx::result r2 = txn.exec(pqxx::prepped{ "update_study_route" },
            pqxx::params{
                id,                     // recid
                created,                // created
                updated,                // updated
                finished,               // finished
                status,                 // status
                route.getBytesSent(),   // bytes_sent
                route.getTimeSpent(),   // time_sent
                route.getObjectsSent()  // objects_sent
            });
        txn.commit();
    }

    return id;
}

void SomiDatabasePgSQL::updateSeriesContentMeta(
    SomiSharedPGSQLConnection& db, int64_t series_id, int delta_images, int64_t delta_dicom_size, int64_t delta_other_size)
{
    if (delta_dicom_size == 0 && delta_other_size && delta_images == 0)
        return;

    pqxx::work txn(*db);

    txn.exec(
        pqxx::prepped{ "update_series_meta" }, pqxx::params{ series_id, delta_dicom_size, delta_other_size, delta_images });

    txn.commit();
}

int64_t SomiDatabasePgSQL::getSeries(
    bool can_create, SomiSharedPGSQLConnection& db, int64_t study_id, const somi::dsi::node& obj)
{
    int64_t id = -1;

    std::string series_uid;

    obj.find(0x0020000e, series_uid, "UNKNOWN");

    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_series" }, pqxx::params{ study_id, series_uid });

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    if (!can_create)
        return 0;

    pqxx::work txn(*db);

    if (id < 0)
    {
        uint64_t tNow = getTimeMilliseconds();

        std::string created, updated, tag_str;
        created = updated = timestampWithZone(tNow);

        std::optional<std::string> modality, institution, station;

        if (obj.find(0x00080060, tag_str))
        {
            modality = SomiDatabase::normalizeName(tag_str);
        }

        if (obj.find(0x00080080, tag_str))
        {
            institution = SomiDatabase::normalizeName(tag_str);
        }

        if (obj.find(0x00081010, tag_str))
        {
            station = SomiDatabase::normalizeName(tag_str);
        }

        pqxx::result r2 = txn.exec(pqxx::prepped{ "insert_series" },
            pqxx::params{
                study_id,                      // 01, fk_study
                series_uid,                    // 02, uid
                modality,                      // 03, modality
                _dsi_to_int(obj, 0x00200011),  // 04, number
                institution,                   // 05, institution
                station                        // 06, station
            });

        txn.commit();
        if (r2.size())
        {
            id = r2.begin().at(0).as<int64_t>();
        }

        if (id < 0)
        {
            _somiVLOG_ERR("Failed to create series %lld, '%s' rec", static_cast<long long>(study_id), series_uid.c_str());
        }
    }

    return id;
}

int64_t SomiDatabasePgSQL::getObject(bool can_create,
    SomiSharedPGSQLConnection& db,
    int64_t series_id,
    const somi::dsi::node& obj,
    int64_t dicom_size,
    int64_t other_size)
{
    int64_t id = -1;
    std::string object_uid;

    obj.find(0x00080018, object_uid, "UNKNOWN");

    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r1 = rxn.exec(pqxx::prepped{ "get_object" }, pqxx::params{ series_id, object_uid });

        if (r1.size())
        {
            id = r1.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    if (!can_create)
        return 0;

    pqxx::work txn(*db);

    pqxx::result r2 = txn.exec(pqxx::prepped{ "insert_object" }, pqxx::params{ series_id, object_uid, dicom_size, other_size });

    txn.commit();

    if (r2.size())
    {
        id = r2.begin().at(0).as<int64_t>();
    }

    if (id < 0)
    {
        _somiVLOG_ERR("Failed to create object %lld, '%s' rec", static_cast<long long>(series_id), object_uid.c_str());
    }
    return id;
}

bool SomiDatabasePgSQL::addObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add object");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t study_id = getStudy(true, **sc, storage_id, cobj);
            if (study_id > 0)
            {
                int64_t series_id = getSeries(true, **sc, study_id, cobj);
                if (series_id > 0)
                {
                    int64_t object_id = getObject(true, **sc, series_id, cobj, dicom_size, other_size);

                    if (object_id <= 0)
                    {
                        _somiVLOG_WARN("Failed to get/create object for series %" PRIi64, series_id);
                    }
                }
                else
                {
                    _somiVLOG_WARN("Failed to get/create series for study %" PRIi64, study_id);
                }
            }
            else
            {
                _somiVLOG_WARN("Failed to get/create study for storage %" PRIi64, storage_id);
            }
        }
        else
        {
            _somiLOG_WARN("Failed to get/create storage");
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

int64_t SomiDatabasePgSQL::updateWorkitem(SomiSharedPGSQLConnection& db, int64_t workitem_id, const somi::dsi::node& obj)
{
    std::string patname, patid;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = SomiDatabase::normalizeName(patname, " \t^", "^");
    patid = SomiDatabase::normalizeName(patid);

    pqxx::work txn(*db);

    std::optional<std::string> modality, sps_station_ae, sps_station_name, sps_perf_phys, sps_id, sps_descr, sps_start_date,
        sps_start_time, sps_start, sps_status;

    somi::dsi::node *sched_seq = obj.findSubTag(0x00400100), *sched_seq_item = NULL;
    if (sched_seq)
    {
        sched_seq_item = sched_seq->findSubTag(0);
    }

    if (sched_seq_item)
    {
        modality = _dsi_to_string(*sched_seq_item, 0x00080060);
        sps_station_ae = _dsi_to_string(*sched_seq_item, 0x00400001);
        sps_station_name = _dsi_to_string(*sched_seq_item, 0x00400010);
        sps_perf_phys = _dsi_to_string(*sched_seq_item, 0x00400006);
        sps_id = _dsi_to_string(*sched_seq_item, 0x00400009);
        sps_descr = _dsi_to_string(*sched_seq_item, 0x00400007);
        sps_start_date = _dsi_to_strdate(*sched_seq_item, 0x00400002);
        sps_start_time = _dsi_to_strtime(*sched_seq_item, 0x00400003);
        if (sps_start_date != std::nullopt && sps_start_time != std::nullopt)
        {
            sps_start = sps_start_date.value() + " " + sps_start_time.value();
        }
        sps_status = _dsi_to_string(*sched_seq_item, 0x00400020);
    }

    txn.exec(pqxx::prepped{ "update_workitem" },
        pqxx::params{
            workitem_id,                               // recid
            timestampWithZone(getTimeMilliseconds()),  // updated
            patname,                                   // pat_name
            patid,                                     // pat_id
            _dsi_to_strdate(obj, 0x00100030),          // pat_birth_date
            _dsi_to_strtime(obj, 0x00100032),          // pat_birth_time
            _dsi_to_string(obj, 0x0020000d),           // study_uid
            _dsi_to_string(obj, 0x00080050),           // accession_number
            _dsi_to_string(obj, 0x00080090),           // ref_phys
            _dsi_to_string(obj, 0x00321032),           // req_phys
            _dsi_to_string(obj, 0x00321060),           // req_proc_descr
            sps_station_ae,                            // sps_station_ae
            sps_station_name,                          // sps_station_name
            sps_perf_phys,                             // sps_perf_phys
            sps_id,                                    // sps_id
            sps_descr,                                 // sps_descr
            sps_start_date,                            // sps_start_date
            sps_start_time,                            // sps_start_time
            sps_start,                                 // sps_start
            sps_status,                                // sps_status
            modality                                   // modality
        });

    txn.commit();

    return workitem_id;
}

int64_t SomiDatabasePgSQL::getWorkitem(SomiSharedPGSQLConnection& db, int64_t storage_id, const std::string& uid)
{
    int64_t id = -1;

    if (1)
    {
        pqxx::read_transaction rxn(*db);

        pqxx::result r = rxn.exec(pqxx::prepped{ "get_workitem" }, pqxx::params{ storage_id, uid });

        if (r.size())
        {
            id = r.begin().at(0).as<int64_t>();
        }
    }

    if (id >= 0)
        return id;

    return 0;
}

int64_t SomiDatabasePgSQL::createWorkitem(
    SomiSharedPGSQLConnection& db, int64_t storage_id, const std::string& uid, const somi::dsi::node& obj)
{
    std::string patname, patid;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = SomiDatabase::normalizeName(patname, " \t^", "^");
    patid = SomiDatabase::normalizeName(patid);

    uint64_t tNow = getTimeMilliseconds();

    std::string created, updated;
    created = updated = timestampWithZone(tNow);


    std::optional<std::string> modality, sps_station_ae, sps_station_name, sps_perf_phys, sps_id, sps_descr, sps_start_date,
        sps_start_time, sps_start, sps_status;

    somi::dsi::node *sched_seq = obj.findSubTag(0x00400100), *sched_seq_item = NULL;
    if (sched_seq)
    {
        sched_seq_item = sched_seq->findSubTag(0);
    }

    if (sched_seq_item)
    {
        modality = _dsi_to_string(*sched_seq_item, 0x00080060);
        sps_station_ae = _dsi_to_string(*sched_seq_item, 0x00400001);
        sps_station_name = _dsi_to_string(*sched_seq_item, 0x00400010);
        sps_perf_phys = _dsi_to_string(*sched_seq_item, 0x00400006);
        sps_id = _dsi_to_string(*sched_seq_item, 0x00400009);
        sps_descr = _dsi_to_string(*sched_seq_item, 0x00400007);
        sps_start_date = _dsi_to_strdate(*sched_seq_item, 0x00400002);
        sps_start_time = _dsi_to_strtime(*sched_seq_item, 0x00400003);
        if (sps_start_date != std::nullopt && sps_start_time != std::nullopt)
        {
            sps_start = sps_start_date.value() + " " + sps_start_time.value();
        }
        sps_status = _dsi_to_string(*sched_seq_item, 0x00400020);
    }

    pqxx::work txn(*db);

    pqxx::result r = txn.exec(pqxx::prepped{ "insert_workitem" },
        pqxx::params{
            created,                           // created
            updated,                           // updated
            storage_id,                        // fk_storage
            uid,                               // uid
            patname,                           // pat_name
            patid,                             // pat_id
            _dsi_to_strdate(obj, 0x00100030),  // pat_birth_date
            _dsi_to_strtime(obj, 0x00100032),  // pat_birth_time
            _dsi_to_string(obj, 0x0020000d),   // study_uid
            _dsi_to_string(obj, 0x00080050),   // accession_number
            _dsi_to_string(obj, 0x00080090),   // ref_phys
            _dsi_to_string(obj, 0x00321032),   // req_phys
            _dsi_to_string(obj, 0x00321060),   // req_proc_descr
            sps_station_ae,                    // sps_station_ae
            sps_station_name,                  // sps_station_name
            sps_perf_phys,                     // sps_perf_phys
            sps_id,                            // sps_id
            sps_descr,                         // sps_descr
            sps_start_date,                    // sps_start_date
            sps_start_time,                    // sps_start_time
            sps_start,                         // sps_start
            sps_status,                        // sps_status
            modality                           // modality
        });

    txn.commit();

    int64_t id = -1;

    txn.commit();

    if (r.size())
    {
        id = r.begin().at(0).as<int64_t>();
    }


    if (id < 0)
    {
        _somiVLOG_ERR("Failed to create workitem '%s' rec", uid.c_str());
    }

    return id;
}

unsigned long SomiDatabasePgSQL::getNumberOfStudiesHandler()
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened");
        return 0;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select count(*) from study s, patient p, storage r where r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid",
                pqxx::params{ storage_id });

            if (!r.empty())
            {
                return r.begin().at(0).as<unsigned long>();
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return 0;
}

unsigned long SomiDatabasePgSQL::getNumberOfImagesHandler(int64_t* dicom_size, int64_t* other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened");
        return 0;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select count(o.recid), sum(o.dicom_size), sum(o.other_size) from object o, series se, study s, patient p, storage r where r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid and se.fk_study=s.recid and o.fk_series=se.recid",
                pqxx::params{ storage_id });

            if (!r.empty())
            {
                if (dicom_size)
                {
                    *dicom_size = r.begin().at(1).is_null() ? 0 : r.begin().at(1).as<int64_t>();
                }
                if (other_size)
                {
                    *other_size = r.begin().at(2).is_null() ? 0 : r.begin().at(2).as<int64_t>();
                }

                unsigned long noi = r.begin().at(0).is_null() ? 0 : r.begin().at(0).as<unsigned long>();

                if (!noi)
                {
                    // fallback for old style database
                    r = txn.exec(
                        "select count(se.num_images), sum(se.dicom_size), sum(se.other_size) from series se, study s, patient p, storage r where r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid and se.fk_study=s.recid",
                        pqxx::params{ storage_id });
                    if (!r.empty())
                    {
                        if (dicom_size)
                        {
                            *dicom_size = r.begin().at(1).is_null() ? 0 : r.begin().at(1).as<int64_t>();
                        }
                        if (other_size)
                        {
                            *other_size = r.begin().at(2).is_null() ? 0 : r.begin().at(2).as<int64_t>();
                        }

                        return r.begin().at(0).is_null() ? 0 : r.begin().at(0).as<unsigned long>();
                    }
                }
                return noi;
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());
    }

    return 0;
}

bool SomiDatabasePgSQL::getStudySizeHandler(
    const std::string& study_uid, uint64_t& objects, uint64_t& dicom_size, uint64_t& other_size)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't find study %s!", study_uid.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::read_transaction rxn((***sc));
            pqxx::result r = rxn.exec(pqxx::prepped{ "get_study_size" }, pqxx::params{ storage_id, study_uid });

            if (!r.empty())
            {
                objects = r.begin().at(0).is_null() ? 0 : r.begin().at(0).as<uint64_t>();
                dicom_size = r.begin().at(1).is_null() ? 0 : r.begin().at(1).as<uint64_t>();
                other_size = r.begin().at(2).is_null() ? 0 : r.begin().at(2).as<uint64_t>();

                return true;
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());
    }

    return false;
}

bool SomiDatabasePgSQL::isStudyExistsHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't find study %s!", uid.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);

        if (storage_id > 0)
        {
            pqxx::read_transaction rxn((***sc));

            pqxx::result r = rxn.exec(pqxx::prepped{ "find_study" }, pqxx::params{ storage_id, uid });

            if (r.size() >= 1)
            {
                return true;
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return false;
}

OFCondition SomiDatabasePgSQL::addWorkitemHandler(const std::string& uid, const somi::dsi::node& obj)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add workitem");
        return EC_IllegalCall;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t workitem_id = createWorkitem(**sc, storage_id, uid, cobj);
            if (workitem_id <= 0)
            {
                _somiVLOG_WARN("Workitem %s is not added", uid.c_str());
                return EC_ItemNotFound;
            }
        }
        else
        {
            _somiVLOG_WARN("Storage %s is not found", m_storageName.c_str());
            return EC_ItemNotFound;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return EC_InternalError;
    }
    catch (const pqxx::unique_violation& e)
    {
        _somiVLOG_ERR("Attempt to add duplicated workitem with uid='%s', Query was: %s", uid.c_str(), e.query().c_str());

        return NET_EC_InvalidSOPInstanceUID;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return EC_InternalError;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition SomiDatabasePgSQL::updateWorkitemHandler(const std::string& uid, const somi::dsi::node& obj)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update workitem");
        return EC_IllegalCall;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(false, **sc);
        if (storage_id > 0)
        {
            int64_t workitem_id = getWorkitem(**sc, storage_id, uid);
            if (workitem_id > 0)
            {
                if (updateWorkitem(**sc, workitem_id, cobj) <= 0)
                    return EC_ItemNotFound;
            }
            else
            {
                _somiVLOG_WARN("Workitem %s is not found", uid.c_str());
                return EC_ItemNotFound;
            }
        }
        else
        {
            _somiVLOG_WARN("Storage %s is not found", m_storageName.c_str());
            return EC_ItemNotFound;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return EC_InternalError;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return EC_InternalError;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition SomiDatabasePgSQL::removeWorkitemHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update workitem");
        return EC_IllegalCall;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(false, **sc);
        if (storage_id > 0)
        {
            somi::dsi::node cobj;

            int64_t workitem_id = getWorkitem(**sc, storage_id, uid);
            if (workitem_id > 0)
            {
                pqxx::work txn((***sc));

                txn.exec("delete from worklist where recid=$1", pqxx::params{ workitem_id });
                txn.commit();
            }
            else
            {
                _somiVLOG_WARN("Workitem %s is not found", uid.c_str());
                return EC_ItemNotFound;
            }
        }
        else
        {
            _somiVLOG_WARN("Storage %s is not found", m_storageName.c_str());
            return EC_ItemNotFound;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return EC_InternalError;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return EC_InternalError;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

bool SomiDatabasePgSQL::getConfigValueHandler(const std::string& name, std::string& value)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't read config %s", name.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        pqxx::read_transaction rxn(***sc);

        pqxx::result r = rxn.exec("select value from config where name=$1", pqxx::params{ name });

        if (r.size())
        {
            value = r.begin().at(0).as<std::string>();
            return true;
        }

        return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return false;
}

bool SomiDatabasePgSQL::setConfigValueHandler(const std::string& name, const std::string& value)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't set config %s", name.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t id = -1;

        {
            pqxx::read_transaction rxn((***sc));

            pqxx::result r = rxn.exec("SELECT recid FROM config where name=$1", pqxx::params{ name });

            if (r.size())
            {
                id = r.begin().at(0).as<int64_t>();
            }
        }
        uint64_t tNow = getTimeMilliseconds();

        std::string created, updated;
        created = updated = timestampWithZone(tNow);

        pqxx::work txn((***sc));

        if (id < 0)
        {
            pqxx::result r
                = txn.exec("INSERT INTO config (created, updated, name, value) VALUES ($1, $2, $3, $4) RETURNING recid",
                    pqxx::params{ created, updated, name, value });
            txn.commit();
        }
        else
        {
            pqxx::result r
                = txn.exec("UPDATE config SET (updated, value) = ($2, $3) WHERE recid=$1", pqxx::params{ id, updated, value });
            txn.commit();
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }
        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::getUncompressedStudiesHandler(std::list<std::string>& uids)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get oldest study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select s.uid, s.compressed from storage r, patient p, study s where r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid and (compressed is null or compressed < s.updated) order by s.created asc",
                pqxx::params{ storage_id });

            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                uids.push_back(r[i][0].c_str());
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::getOldestStudyHandler(
    const std::list<unsigned int>& retention, std::list<std::string>& uids, int limit, int offset)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get oldest study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_
                = "select s.uid, array_to_string(ARRAY(select distinct modality from series where series.fk_study = s.recid order by modality asc), ',') as modality from storage r, patient p, study s where r.recid="
                + std::to_string(storage_id) + " and p.fk_storage=r.recid and s.fk_patient=p.recid";

            std::string where_;

            for (auto& days : retention)
            {
                if (days > 0)
                {
                    if (where_.length())
                        where_ += " or ";
                    where_ = "s.created < (timestamp with time zone '" + timestampWithZone(getTimeMilliseconds())
                        + "' - interval '" + std::to_string(days) + " days')";
                }
            }

            if (where_.length())
            {
                sql_ += " and (" + where_ + ")";
            }

            sql_ += " order by s.created asc";

            if (limit > 0)
            {
                sql_ += " limit " + std::to_string(limit);
            }

            if (offset > 0)
            {
                sql_ += " offset " + std::to_string(offset);
            }

            _somiVLOG_DEBUG("Select oldest by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                uids.push_back(r[i][0].c_str());
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::getOldestWorkitemHandler(unsigned int period, std::list<std::string>& uids, int limit)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get oldest workitem!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_ = "select w.uid from storage r, worklist w where r.recid=" + std::to_string(storage_id)
                + " and w.fk_storage=r.recid";

            std::string where_;

            if (period)
            {
                where_ = "(w.sps_start IS NULL and w.created < (timestamp with time zone '"
                    + timestampWithZone(getTimeMilliseconds()) + "' - interval '" + u2ostr(period)
                    + "')) or (w.sps_start IS NOT NULL and w.sps_start < (timestamp '"
                    + timestampWithZone(getTimeMilliseconds()) + "' - interval '" + u2ostr(period) + "'))";
            }

            if (where_.length())
            {
                sql_ += " and (" + where_ + ")";
            }

            sql_ += " order by w.created asc";

            if (limit > 0)
            {
                sql_ += " limit " + std::to_string(limit);
            }

            _somiVLOG_DEBUG("Select oldest workitem by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                uids.push_back(r[i][0].c_str());
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::getUnfinishedStudyRoutesHandler(unsigned int for_last_sec, std::list<std::string>& uids)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get unfinished routes!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_
                = "select s.uid from route r, study s, patient p where r.finished is null and r.fk_study=s.recid and s.fk_patient=p.recid and p.fk_storage="
                + std::to_string(storage_id) + " and r.created >= (timestamp with time zone '"
                + timestampWithZone(getTimeMilliseconds()) + "' - interval '" + std::to_string(for_last_sec)
                + "') order by r.created";

            _somiVLOG_DEBUG("Select unfinished routes by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                uids.push_back(r[i][0].c_str());
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

namespace database_pgsql
{
enum DB_MAPPING_FIELD_TYPE
{
    dmftText = 0,  // text case insensitive compare (using upper(xxx) index)
    dmftDate,
    dmftTime,
    dmftDateTime,
    dmftInteger,
    dmftBool,
    dmftNull,
    dmftTextCSC  // text case sensitive compare
};

struct OBJECT_TO_DB_MAPPING
{
    const char* dbname;
    uint16_t field_group;
    uint16_t field_element;
    DB_MAPPING_FIELD_TYPE field_type;
    const char* path_str;
};

static const OBJECT_TO_DB_MAPPING PatientLevelMapping[] = { { "name", 0x0010, 0x0010, dmftText, NULL },
    { "id", 0x0010, 0x0020, dmftText, NULL }
#ifdef ENABLED_FAST_SEARCHING
    ,
    { "id_issuer", 0x0010, 0x0021, dmftText, NULL },
    { "birth_date", 0x0010, 0x0030, dmftDate, NULL },
    { "birth_time", 0x0010, 0x0032, dmftTime, NULL },
    { "sex", 0x0010, 0x0040, dmftText, NULL },
    { "medical_alerts", 0x0010, 0x2000, dmftText, NULL },
    { "ethnic_group", 0x0010, 0x2160, dmftText, NULL },
    { "military_rank", 0x0010, 0x1080, dmftText, NULL },
    { "other_names", 0x0010, 0x1001, dmftText, NULL },
    { "other_ids", 0x0010, 0x1000, dmftText, NULL },
    { "phone_numbers", 0x0010, 0x2154, dmftText, NULL },
    { "address", 0x0010, 0x1040, dmftText, NULL },
    { "comments", 0x0010, 0x4000, dmftText, NULL }
#endif  // ENABLED_FAST_SEARCHING
};
static size_t PatientLevelMappingSize = sizeof(PatientLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

static const OBJECT_TO_DB_MAPPING StudyLevelMapping[] = { { "created", 0x7D73, 0x1030, dmftDateTime, NULL },
    { "updated", 0x7D73, 0x1031, dmftDateTime, NULL },
    { "completed", 0x7D73, 0x1034, dmftNull, NULL },
    { "is_onhold", 0x7D73, 0x1032, dmftBool, NULL },
    { "routed", 0x7D73, 0x1033, dmftInteger, NULL },
    { "commited", 0x7D73, 0x1035, dmftInteger, NULL },
    { "uid", 0x0020, 0x000d, dmftTextCSC, NULL },
    { "study_date", 0x0008, 0x0020, dmftDate, NULL },
    { "study_time", 0x0008, 0x0030, dmftTime, NULL },
    { "accession_number", 0x0008, 0x0050, dmftText, NULL },
    { "study_id", 0x0020, 0x0010, dmftText, NULL },
    { "refphysname", 0x0008, 0x0090, dmftText, NULL },
    { "description", 0x0008, 0x1030, dmftText, NULL },
    { "patient_age", 0x0010, 0x1010, dmftText, NULL },
    { "patient_size", 0x0010, 0x1020, dmftText, NULL },
    { "patient_weight", 0x0010, 0x1030, dmftText, NULL },
    { "occupation", 0x0010, 0x2180, dmftText, NULL },
    { "patient_state", 0x0038, 0x0500, dmftText, NULL },
    { "pregnancy_status", 0x0010, 0x21C0, dmftInteger, NULL },
    { "local_ae", 0x0002, 0x0018, dmftText, NULL },
    { "local_ae", 0x7D73, 0x1038, dmftText, NULL },
    { "local_host", 0x7D73, 0x1040, dmftText, NULL },
    { "local_port", 0x7D73, 0x1041, dmftInteger, NULL },
    { "source_ae", 0x0002, 0x0016, dmftText, NULL },
    { "source_ae", 0x7D73, 0x1036, dmftText, NULL },
    { "source_ae", 0x0002, 0x0017, dmftText, NULL },
    { "source_ae", 0x7D73, 0x1037, dmftText, NULL },
    { "source_host", 0x7D73, 0x1039, dmftText, NULL } };
static size_t StudyLevelMappingSize = sizeof(StudyLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

static const OBJECT_TO_DB_MAPPING SeriesLevelMapping[] = { { "uid", 0x0020, 0x000e, dmftTextCSC, NULL },
    { "modality", 0x0008, 0x0060, dmftTextCSC, NULL },
    { "modality", 0x0008, 0x0061, dmftTextCSC, NULL },
    { "number", 0x0020, 0x0011, dmftInteger, NULL },
    { "institution", 0x0008, 0x0080, dmftText, NULL },
    { "station", 0x0008, 0x1010, dmftText, NULL } };
static size_t SeriesLevelMappingSize = sizeof(SeriesLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

static const OBJECT_TO_DB_MAPPING ImageLevelMapping[] = { { "uid", 0x0008, 0x0018, dmftTextCSC, NULL } };
static size_t ImageLevelMappingSize = sizeof(ImageLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

static const OBJECT_TO_DB_MAPPING WorklistLevelMapping[] = { { "study_uid", 0x0020, 0x000d, dmftTextCSC, NULL },
    { "accession_number", 0x0008, 0x0050, dmftText, NULL },
    { "modality", 0x0008, 0x0060, dmftText, "(0040,0100)[0].(0008,0060)" },
    { "pat_id", 0x0010, 0x0020, dmftText, NULL },
    { "pat_name", 0x0010, 0x0010, dmftText, NULL },
    { "pat_birth_date", 0x0010, 0x0030, dmftDate, NULL },
    { "pat_birth_time", 0x0010, 0x0032, dmftTime, NULL },
    { "ref_phys", 0x0008, 0x0090, dmftText, NULL },
    { "req_phys", 0x0032, 0x1032, dmftText, NULL },
    { "req_proc_descr", 0x0032, 0x1060, dmftText, NULL },
    { "sps_station_ae", 0x0000, 0x0000, dmftText, "(0040,0100)[0].(0040,0001)" },
    { "sps_station_name", 0x0000, 0x0000, dmftText, "(0040,0100)[0].(0040,0010)" },
    { "sps_perf_phys", 0x0000, 0x0000, dmftText, "(0040,0100)[0].(0040,0006)" },
    { "sps_id", 0x0000, 0x0000, dmftTextCSC, "(0040,0100)[0].(0040,0009)" },
    { "sps_descr", 0x0000, 0x0000, dmftTextCSC, "(0040,0100)[0].(0040,0007)" },
    { "sps_start_date", 0x0000, 0x0000, dmftDate, "(0040,0100)[0].(0040,0002)" },
    { "sps_start_time", 0x0000, 0x0000, dmftTime, "(0040,0100)[0].(0040,0003)" },
    { "sps_start", 0x7D73, 0x10A8, dmftDateTime, NULL },
    { "sps_status", 0x0000, 0x0000, dmftText, "(0040,0100)[0].(0040,0020)" } };

static size_t WorklistLevelMappingSize = sizeof(WorklistLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

struct OBJECT_TO_DB_RECOGNIZED
{
    DB_MAPPING_FIELD_TYPE field_type;
    std::string field_name;
    OFVector<std::string> field_values;
};

struct OBJECT_TO_DB_MAPPING_AND_SIZE
{
    const OBJECT_TO_DB_MAPPING* m;
    size_t s;
};

const OBJECT_TO_DB_MAPPING_AND_SIZE ExamsPsqlMappedFields[] = { { PatientLevelMapping, PatientLevelMappingSize },
    { StudyLevelMapping, StudyLevelMappingSize },
    { SeriesLevelMapping, SeriesLevelMappingSize },
    { ImageLevelMapping, ImageLevelMappingSize },
    { NULL, 0 } };

const OBJECT_TO_DB_MAPPING_AND_SIZE WorklistPsqlMappedFields[]
    = { { WorklistLevelMapping, WorklistLevelMappingSize }, { NULL, 0 } };
}

using namespace database_pgsql;

static bool preparePatternMatch(std::string& str)
{
    bool hasPattern = false;
    size_t size = str.length();

    for (size_t i = 0; i < size; i++)
    {
        if (str[i] == '*')
        {
            str[i] = '%';
            hasPattern = true;
        }
        else if (str[i] == '?')
        {
            str[i] = '_';
            hasPattern = true;
        }
        else
        {
            //            str[i] = (char ) toupper(str[i]);
        }
    }

    return hasPattern;
}

static void removeWildcard(std::string& str)
{
    if (str[str.length() - 1] == '*')
        str.resize(str.length() - 1);
}

static bool hasDBUnmappedFields(
    const database_pgsql::OBJECT_TO_DB_MAPPING_AND_SIZE* PsqlMappedFields, const somi::dsi::node& obj, std::string path)
{
    for (unsigned int i = 0; i < obj.get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = obj.get_tag(i);
        if (!item)
            return true;

        if (hasContainer(item))
        {
            if (!isArray(item))
                // SQ должна быть типа Array
                return true;

            somi::dsi::node* subitem = itemToNode(item);
            unsigned int seq_num_items = subitem->get_num_tags();

            for (unsigned int idx = 0; idx < seq_num_items; idx++)
            {
                somi::dsi::tag_item* tag_subitem = subitem->get_tag(idx);
                if (!isMap(tag_subitem))
                    // SQ Item должна быть типа Map
                    return true;

                somi::dsi::node* seq_subitem = itemToNode(tag_subitem);
                if (!seq_subitem)
                    return true;

                char f[256];
                std::string ttpath = path;
                ttpath.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%s(%04X,%04X)[%u]",
                        (path.length() ? "." : ""),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        idx)));
                if (hasDBUnmappedFields(PsqlMappedFields, *seq_subitem, ttpath))
                {
                    return true;
                }
            }
        }
        else
        {
            bool knownField = false;
            unsigned int group = (item->name >> 16) & 0xffff, element = item->name & 0xffff;

            if (group == 0x0008 && element == 0x0005)
                continue;

            OFVector<std::string> values;

            obj.getStrings(item, values);

            if (values.size())
            {
                if (path.length())
                {
                    // we are in sequence, only path matching is possible
                    char f[256];
                    std::string ttpath = path;
                    ttpath.append(f,
                        static_cast<size_t>(
                            snprintf(f, sizeof(f), "%s(%04X,%04X)", (path.length() ? "." : ""), group, element)));

                    for (size_t k = 0; PsqlMappedFields[k].m; k++)
                    {
                        for (size_t m = 0; m < PsqlMappedFields[k].s; m++)
                        {
                            if (PsqlMappedFields[k].m[m].path_str && ttpath == PsqlMappedFields[k].m[m].path_str)
                            {
                                knownField = true;
                                break;
                            }
                        }
                        if (knownField)
                            break;
                    }
                }
                else
                {
                    // root item, can match by (group, element)

                    for (size_t k = 0; PsqlMappedFields[k].m; k++)
                    {
                        for (size_t m = 0; m < PsqlMappedFields[k].s; m++)
                        {
                            if (PsqlMappedFields[k].m[m].field_group || PsqlMappedFields[k].m[m].field_element)
                            {
                                if (PsqlMappedFields[k].m[m].field_group == group
                                    && PsqlMappedFields[k].m[m].field_element == element)
                                {
                                    knownField = true;
                                    break;
                                }
                            }
                        }
                        if (knownField)
                            break;
                    }
                }
                if (!knownField)
                {
                    somiVLOG_INFO("unmatched (%04x, %04x)", group, element);
                    return true;
                }
            }
        }
    }

    return false;
}

static void objectToMappingArray(const somi::dsi::node& obj,
    const OBJECT_TO_DB_MAPPING* mapping,
    size_t mapping_size,
    std::vector<OBJECT_TO_DB_RECOGNIZED>& array,
    std::string path)
{
    for (unsigned int i = 0; i < obj.get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = obj.get_tag(i);
        if (!item)
            // just to make sure, situation is not possible
            continue;

        if (hasContainer(item))
        {
            if (!isArray(item))
                // SQ должна быть типа Array
                continue;

            somi::dsi::node* subitem = itemToNode(item);
            unsigned int seq_num_items = subitem->get_num_tags();

            for (unsigned int idx = 0; idx < seq_num_items; idx++)
            {
                somi::dsi::tag_item* tag_subitem = subitem->get_tag(idx);
                if (!isMap(tag_subitem))
                    // SQ Item должна быть типа Map
                    continue;

                somi::dsi::node* seq_subitem = itemToNode(tag_subitem);

                if (!seq_subitem)
                    continue;

                char f[256];
                std::string ttpath = path;
                ttpath.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%s(%04X,%04X)[%u]",
                        (path.length() ? "." : ""),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        idx)));
                objectToMappingArray(*seq_subitem, mapping, mapping_size, array, ttpath);
            }
        }
        else
        {
            unsigned int group = (item->name >> 16) & 0xffff, element = item->name & 0xffff;

            OBJECT_TO_DB_RECOGNIZED obj_db_field;
            obj.getStrings(item, obj_db_field.field_values);

            if (obj_db_field.field_values.size())
            {
                if (path.length())
                {
                    // we are in sequence, only path matching is possible
                    char f[256];
                    std::string ttpath = path;
                    ttpath.append(f,
                        static_cast<size_t>(
                            snprintf(f, sizeof(f), "%s(%04X,%04X)", (path.length() ? "." : ""), group, element)));

                    for (size_t m = 0; m < mapping_size; m++)
                    {
                        if (mapping[m].path_str && ttpath == mapping[m].path_str)
                        {
                            obj_db_field.field_type = mapping[m].field_type;
                            obj_db_field.field_name = mapping[m].dbname;

                            array.push_back(obj_db_field);
                            break;
                        }
                    }
                }
                else
                {
                    // root item, can match by (group, element)

                    for (size_t m = 0; m < mapping_size; m++)
                    {
                        if (mapping[m].field_group || mapping[m].field_element)
                        {
                            if (mapping[m].field_group == group && mapping[m].field_element == element)
                            {
                                obj_db_field.field_type = mapping[m].field_type;
                                obj_db_field.field_name = mapping[m].dbname;

                                array.push_back(obj_db_field);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}

static bool mappingToSQL(pqxx::connection_base& conn,
    const char* prefix,
    const OBJECT_TO_DB_MAPPING* mapping,
    size_t mapping_size,
    const somi::dsi::node& pattern,
    std::string& sql)
{
    std::vector<OBJECT_TO_DB_RECOGNIZED> obj_db_fields;

    objectToMappingArray(pattern, mapping, mapping_size, obj_db_fields, "");

    for (const auto& f : obj_db_fields)
    {
        if (f.field_values.size())
        {
            std::string tag_sql;
            std::string field_name;

            int num_added = 0;
            size_t size = f.field_values.size();

            if (prefix)
                field_name += prefix;
            field_name += f.field_name;

            for (size_t j = 0; j < size; j++)
            {
                std::string value = f.field_values.at(j);

                somi::strutil::trim(value);

                if (value.length() && value != "*")
                {
                    num_added++;
                    if (tag_sql.length())
                        tag_sql += " or ";

                    switch (f.field_type)
                    {
                        case dmftDate:
                            removeWildcard(value);
                            if (value[0] == '-')
                            {
                                OFDate date;

                                if (!date.setISOFormattedDate(value.substr(1)))
                                    return false;
                                tag_sql += field_name;
                                tag_sql += "<=" + _sql_safe_value(conn, date);
                            }
                            else if (value[value.length() - 1] == '-')
                            {
                                OFDate date;

                                if (!date.setISOFormattedDate(value.substr(0, value.length() - 1)))
                                    return false;
                                tag_sql += field_name;
                                tag_sql += ">=" + _sql_safe_value(conn, date);
                            }
                            else
                            {
                                size_t pos = value.find('-');
                                if (pos != std::string::npos)
                                {
                                    OFDate date1, date2;
                                    if (!date2.setISOFormattedDate(value.substr(pos + 1)))
                                        return false;
                                    if (!date1.setISOFormattedDate(value.substr(0, pos)))
                                        return false;
                                    tag_sql += "(" + field_name;
                                    tag_sql += ">=" + _sql_safe_value(conn, date1) + " and ";
                                    tag_sql += field_name + "<=" + _sql_safe_value(conn, date2) + ")";
                                }
                                else
                                {
                                    OFDate date;

                                    if (!date.setISOFormattedDate(value))
                                        return false;

                                    tag_sql += field_name;
                                    tag_sql += "=" + _sql_safe_value(conn, date);
                                }
                            }
                            break;
                        case dmftTime:
                            removeWildcard(value);
                            if (value[0] == '-')
                            {
                                OFTime time;

                                if (!time.setISOFormattedTime(value.substr(1)))
                                    return false;
                                tag_sql += field_name;
                                tag_sql += "<=" + _sql_safe_value(conn, time);
                            }
                            else if (value[value.length() - 1] == '-')
                            {
                                OFTime time;

                                if (!time.setISOFormattedTime(value.substr(0, value.length() - 1)))
                                    return false;
                                tag_sql += field_name;
                                tag_sql += ">=" + _sql_safe_value(conn, time);
                            }
                            else
                            {
                                size_t pos = value.find('-');
                                if (pos != std::string::npos)
                                {
                                    OFTime time1, time2;
                                    if (!time2.setISOFormattedTime(value.substr(pos + 1)))
                                        return false;
                                    if (!time1.setISOFormattedTime(value.substr(0, pos)))
                                        return false;
                                    tag_sql += "(" + field_name;
                                    tag_sql += ">=" + _sql_safe_value(conn, time1) + " and ";
                                    tag_sql += field_name + "<=" + _sql_safe_value(conn, time2) + ")";
                                }
                                else
                                {
                                    OFTime time;

                                    if (!time.setISOFormattedTime(value))
                                        return false;

                                    tag_sql += field_name;
                                    tag_sql += "=" + _sql_safe_value(conn, time);
                                }
                            }
                            break;
                        case dmftDateTime:
                            removeWildcard(value);
                            if (value[0] == '-')
                            {
                                time_t date;

                                std::string fdate = value.substr(1);
                                if (fdate.length() == 8)
                                    fdate += "235959";

                                if (!dtvr2epoch(date, fdate))
                                {
                                    somiVLOG_WARN("Failed to parse -DT %s", fdate.c_str());
                                    return false;
                                }

                                tag_sql += field_name;
                                tag_sql += "<=" + _sql_safe_value(conn, epoch2utctime_str(date, true));
                            }
                            else if (value[value.length() - 1] == '-')
                            {
                                time_t date;

                                std::string fdate = value.substr(0, value.length() - 1);
                                if (fdate.length() == 8)
                                    fdate += "000000";

                                if (!dtvr2epoch(date, fdate))
                                {
                                    somiVLOG_WARN("Failed to parse DT- %s", fdate.c_str());
                                    return false;
                                }

                                tag_sql += field_name;
                                tag_sql += ">=" + _sql_safe_value(conn, epoch2utctime_str(date, true));
                            }
                            else
                            {
                                size_t pos = 0;
                                for (pos = value.length(); pos > 0; pos--)
                                {
                                    if (value[pos - 1] == '-')
                                    {
                                        if ((value.length() - pos) > 6)
                                            break;
                                    }
                                }
                                if (pos != 0)
                                {
                                    time_t date1, date2;

                                    std::string fdate1 = value.substr(pos);
                                    if (fdate1.length() == 8)
                                        fdate1 += "235959";

                                    std::string fdate2 = value.substr(0, pos - 1);
                                    if (fdate2.length() == 8)
                                        fdate2 += "000000";

                                    if (!dtvr2epoch(date2, fdate1))
                                    {
                                        somiVLOG_WARN("Failed to parse DT-DT %s-%s", fdate1.c_str(), fdate2.c_str());
                                        return false;
                                    }

                                    if (!dtvr2epoch(date1, fdate2))
                                    {
                                        somiVLOG_WARN("Failed to parse DT-DT %s-%s", fdate1.c_str(), fdate2.c_str());
                                        return false;
                                    }
                                    tag_sql += "(" + field_name;
                                    tag_sql += ">=" + _sql_safe_value(conn, epoch2utctime_str(date1, true)) + " and ";
                                    tag_sql += field_name + "<=" + _sql_safe_value(conn, epoch2utctime_str(date2, true)) + ")";
                                }
                                else
                                {
                                    time_t date;

                                    if (value.length() != 8)
                                    {
                                        if (!dtvr2epoch(date, value))
                                        {
                                            somiVLOG_WARN("Failed to parse DT %s", value.c_str());
                                            return false;
                                        }

                                        tag_sql += "date_trunc('seconds', " + field_name + ")";
                                        tag_sql += "=" + _sql_safe_value(conn, epoch2utctime_str(date, true));
                                    }
                                    else
                                    {
                                        time_t date1, date2;

                                        if (!dtvr2epoch(date1, value + "000000"))
                                        {
                                            somiVLOG_WARN("Failed to parse DT %s0000", value.c_str());
                                            return false;
                                        }
                                        if (!dtvr2epoch(date2, value + "235959"))
                                        {
                                            somiVLOG_WARN("Failed to parse DT %s235959", value.c_str());
                                            return false;
                                        }
                                        tag_sql += "(" + field_name;
                                        tag_sql += ">=" + _sql_safe_value(conn, epoch2utctime_str(date1, true)) + " and ";
                                        tag_sql
                                            += field_name + "<=" + _sql_safe_value(conn, epoch2utctime_str(date2, true)) + ")";
                                    }
                                }
                            }
                            break;
                        case dmftText:
                            tag_sql += "upper(";
                            tag_sql += field_name;
                            tag_sql += ")";

                            if (preparePatternMatch(value))
                            {
                                tag_sql += " LIKE ";
                                tag_sql += _sql_safe_value(conn, value, true);
                            }
                            else
                            {
                                tag_sql += "=";
                                tag_sql += _sql_safe_value(conn, value, true);
                            }
                            break;
                        case dmftTextCSC:
                            tag_sql += field_name;

                            if (preparePatternMatch(value))
                            {
                                tag_sql += " LIKE ";
                                tag_sql += _sql_safe_value(conn, value);
                            }
                            else
                            {
                                tag_sql += "=";
                                tag_sql += _sql_safe_value(conn, value);
                            }
                            break;
                        case dmftInteger:
                            tag_sql += field_name;
                            tag_sql += "=";
                            tag_sql += std::to_string(ostr2int64(value));
                            break;
                        case dmftNull:
                            tag_sql += field_name + " IS";
                            tag_sql += (value.length() == 0 || atoi(value.c_str()) == 0) ? "" : " NOT";
                            tag_sql += " NULL";
                            break;
                        case dmftBool:
                            tag_sql += field_name;
                            tag_sql += "=";
                            tag_sql += _sql_safe_value(
                                conn, static_cast<bool>(((value.length() == 0 || atoi(value.c_str()) == 0) ? 0 : 1)));
                            break;
                    }
                }
            }

            if (tag_sql.length())
            {
                if (sql.length())
                    sql += " and ";
                if (num_added > 1)
                    sql += "(";
                sql += tag_sql;
                if (num_added > 1)
                    sql += ")";
            }
        }
    }

    return true;
}

static int sortingToExamsSQL([[maybe_unused]] pqxx::connection_base& conn,
    const deDicomQuery& qp,
    const char* p_alias,
    const char* s_alias,
    const char* sr_alias,
    const char* i_alias,
    [[maybe_unused]] const somi::dsi::node& pattern,
    std::string& sql)
{
    int r = 0;

    for (unsigned int i = 0; i < qp.size(); i++)
    {
        std::string field_name;
        const SomiDicomQuerySorti& qps = qp.at(i);

        if (!field_name.length() && p_alias)
        {
            for (unsigned int j = 0; j < PatientLevelMappingSize; j++)
            {
                if (qps.match(PatientLevelMapping[j].field_group,
                        PatientLevelMapping[j].field_element,
                        PatientLevelMapping[j].path_str))
                {
                    field_name = std::string(p_alias) + PatientLevelMapping[j].dbname;
                    r |= 1;
                    break;
                }
            }
        }

        if (!field_name.length() && s_alias)
        {
            for (unsigned int j = 0; j < StudyLevelMappingSize; j++)
            {
                if (qps.match(
                        StudyLevelMapping[j].field_group, StudyLevelMapping[j].field_element, StudyLevelMapping[j].path_str))
                {
                    field_name = std::string(s_alias) + StudyLevelMapping[j].dbname;
                    r |= 2;
                    break;
                }
            }
        }
        if (!field_name.length() && sr_alias)
        {
            for (unsigned int j = 0; j < SeriesLevelMappingSize; j++)
            {
                if (qps.match(
                        SeriesLevelMapping[j].field_group, SeriesLevelMapping[j].field_element, SeriesLevelMapping[j].path_str))
                {
                    field_name = std::string(sr_alias) + SeriesLevelMapping[j].dbname;
                    r |= 4;
                    break;
                }
            }
        }
        if (!field_name.length() && i_alias)
        {
            for (unsigned int j = 0; j < ImageLevelMappingSize; j++)
            {
                if (qps.match(
                        ImageLevelMapping[j].field_group, ImageLevelMapping[j].field_element, ImageLevelMapping[j].path_str))
                {
                    field_name = std::string(i_alias) + ImageLevelMapping[j].dbname;
                    r |= 8;
                    break;
                }
            }
        }
        // return false just to signalize about partial matching
        if (!field_name.length())
            return 0;

        if (sql.length())
            sql += ", ";

        sql += field_name;

        sql += qps.asc() ? " asc" : " desc";
    }

    return r;
}

static int sortingToWorklistSQL([[maybe_unused]] pqxx::connection_base& conn,
    const deDicomQuery& qp,
    const char* w_alias,
    [[maybe_unused]] const somi::dsi::node& pattern,
    std::string& sql)
{
    int r = 0;

    for (unsigned int i = 0; i < qp.size(); i++)
    {
        std::string field_name;
        const SomiDicomQuerySorti& qps = qp.at(i);

        if (!field_name.length() && w_alias)
        {
            for (unsigned int j = 0; j < WorklistLevelMappingSize; j++)
            {
                if (qps.match(WorklistLevelMapping[j].field_group,
                        WorklistLevelMapping[j].field_element,
                        WorklistLevelMapping[j].path_str))
                {
                    field_name = std::string(w_alias) + WorklistLevelMapping[j].dbname;
                    r |= 1;
                    break;
                }
            }
        }

        // return false just to signalize about partial matching
        if (!field_name.length())
            return 0;

        if (sql.length())
            sql += ", ";

        sql += field_name;

        sql += qps.asc() ? " asc" : " desc";
    }

    return r;
}

// returns list if sorted pairs <study uid, dummy string>
bool SomiDatabasePgSQL::findPatientHandler(const deDicomQuery& qp,
    const somi::dsi::node& pattern,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    std::string sqlWhere, sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find patient!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        matched = !hasDBUnmappedFields(ExamsPsqlMappedFields, cobj, "");

        if (!mappingToSQL((***sc), "p.", PatientLevelMapping, PatientLevelMappingSize, cobj, sqlWhere))
            return false;

        sorted = sortingToExamsSQL((***sc), qp, "p.", "s.", NULL, NULL, cobj, sqlSort);

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_ = "select s.uid from study s, patient p where s.fk_patient=p.recid and p.fk_storage="
                + std::to_string(storage_id);

            if (sqlWhere.length())
                sql_ += " and " + sqlWhere;

            if (sqlSort.length())
            {
                sql_ += " order by " + sqlSort;
            }
            else
            {
                sql_ += " order by s.created desc";
            }

            _somiVLOG_DEBUG("Find patient by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            const char* prev_str = "";
            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                const char* curr_uid = r[i][0].c_str();
                if (strcmp(curr_uid, prev_str))
                {
                    result.emplace_back(curr_uid, "1");
                    prev_str = curr_uid;
                }
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

// returns list if sorted pairs <study uid, dummy string>
bool SomiDatabasePgSQL::findStudyHandler(const deDicomQuery& qp,
    const somi::dsi::node& pattern,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    std::string sqlWhere, sqlWhere1, sqlWhere2, sqlWhere3, sqlWhere4;
    std::string sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        matched = !hasDBUnmappedFields(ExamsPsqlMappedFields, cobj, "");

        if (!mappingToSQL((***sc), "p.", PatientLevelMapping, PatientLevelMappingSize, cobj, sqlWhere1))
            return false;

        if (!mappingToSQL((***sc), "s.", StudyLevelMapping, StudyLevelMappingSize, cobj, sqlWhere2))
            return false;

        if (!mappingToSQL((***sc), "ss.", SeriesLevelMapping, SeriesLevelMappingSize, cobj, sqlWhere3))
            return false;

        if (!mappingToSQL((***sc), "o.", ImageLevelMapping, ImageLevelMappingSize, cobj, sqlWhere4))
            return false;

        sqlWhere = sqlWhere1;

        if (sqlWhere2.length())
        {
            if (sqlWhere1.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere2;
        }

        if (sqlWhere3.length())
        {
            if (sqlWhere1.length() || sqlWhere2.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere3;
        }

        if (sqlWhere4.length())
        {
            if (sqlWhere1.length() || sqlWhere2.length() || sqlWhere3.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere4;
        }

        int srflag = sortingToExamsSQL((***sc), qp, "p.", "s.", "ss.", "o.", cobj, sqlSort);
        sorted = srflag != 0;

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_;

            if (sqlWhere4.length() > 0 || (srflag & 8))
            {
                // image level query, slowest
                sql_
                    = "select s.uid from object o, series ss, study s, patient p where o.fk_series=ss.recid and ss.fk_study=s.recid and s.fk_patient=p.recid and p.fk_storage="
                    + std::to_string(storage_id);
            }
            else if (sqlWhere3.length() > 0 || (srflag & 4))
            {
                // a little faster using series level
                sql_
                    = "select s.uid from series ss, study s, patient p where ss.fk_study=s.recid and s.fk_patient=p.recid and p.fk_storage="
                    + std::to_string(storage_id);
            }
            else
            {
                // fastest search only by patient and study levels
                sql_ = "select s.uid from study s, patient p where s.fk_patient=p.recid and p.fk_storage="
                    + std::to_string(storage_id);
            }

            if (sqlWhere.length())
                sql_ += " and " + sqlWhere;

            if (sqlSort.length())
            {
                sql_ += " order by " + sqlSort;
            }
            else
            {
                sql_ += " order by s.created desc";
            }

            _somiVLOG_DEBUG("Find study by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            _somiVLOG_DEBUG("Found %u db records", static_cast<unsigned int>(r.size()));

            std::unordered_set<std::string> uniq_study;
            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                std::string curr_uid = pqxx::to_string(r[i][0]);
                if (uniq_study.insert(curr_uid).second)
                {
                    result.emplace_back(std::move(curr_uid), "1");
                }
            }
            _somiVLOG_DEBUG("Found %zu studies", result.size());
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

// returns list if sorted pairs <study uid, series uid>
bool SomiDatabasePgSQL::findSeriesHandler(const deDicomQuery& qp,
    const somi::dsi::node& pattern,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    std::string sqlWhere, sqlWhere1, sqlWhere2, sqlWhere3;
    std::string sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        matched = !hasDBUnmappedFields(ExamsPsqlMappedFields, cobj, "");

        if (!mappingToSQL((***sc), "p.", PatientLevelMapping, PatientLevelMappingSize, cobj, sqlWhere1))
            return false;

        if (!mappingToSQL((***sc), "s.", StudyLevelMapping, StudyLevelMappingSize, cobj, sqlWhere2))
            return false;

        if (!mappingToSQL((***sc), "ss.", SeriesLevelMapping, SeriesLevelMappingSize, cobj, sqlWhere3))
            return false;

        sqlWhere = sqlWhere1;

        if (sqlWhere2.length())
        {
            if (sqlWhere1.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere2;
        }

        if (sqlWhere3.length())
        {
            if (sqlWhere1.length() || sqlWhere2.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere3;
        }

        sorted = sortingToExamsSQL((***sc), qp, "p.", "s.", "ss.", NULL, cobj, sqlSort);

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_
                = "select ss.recid, s.uid, ss.uid from series ss, study s, patient p where ss.fk_study=s.recid and s.fk_patient=p.recid and p.fk_storage="
                + std::to_string(storage_id);

            if (sqlWhere.length())
                sql_ += " and " + sqlWhere;

            if (sqlSort.length())
            {
                sql_ += " order by " + sqlSort;
            }
            else
            {
                sql_ += " order by ss.recid desc";
            }

            _somiVLOG_DEBUG("Find series by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            somi::list pre_list;

            _somiVLOG_DEBUG("Found %u db series records", static_cast<unsigned int>(r.size()));
            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                if (!r[i][0].is_null() && !r[i][1].is_null())
                {
                    pre_list.Add(r[i][1].as<std::string>(), r[i][0].as<std::string>(), true);
                }
            }

            std::string r_study_uid, r_series_recid;

            pre_list.Reverse();
            pre_list.Start();
            while (pre_list.Next(r_study_uid, r_series_recid))
            {
                r = txn.exec(pqxx::prepped{ "get_series_fob" }, pqxx::params{ atoi(r_series_recid.c_str()) });

                if (r.size() >= 1)
                {
                    const char* r_object_uid = r[0][1].c_str();
                    result.emplace_back(r_study_uid, r_object_uid);
                }
            }
            _somiVLOG_DEBUG("Found %zu object records", result.size());
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

// returns list if sorted pairs <study uid, image uid>
bool SomiDatabasePgSQL::findImageHandler(const deDicomQuery& qp,
    const somi::dsi::node& pattern,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    std::string sqlWhere, sqlWhere1, sqlWhere2, sqlWhere3, sqlWhere4;
    std::string sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        matched = !hasDBUnmappedFields(ExamsPsqlMappedFields, cobj, "");

        if (!mappingToSQL((***sc), "p.", PatientLevelMapping, PatientLevelMappingSize, cobj, sqlWhere1))
            return false;

        if (!mappingToSQL((***sc), "s.", StudyLevelMapping, StudyLevelMappingSize, cobj, sqlWhere2))
            return false;

        if (!mappingToSQL((***sc), "ss.", SeriesLevelMapping, SeriesLevelMappingSize, cobj, sqlWhere3))
            return false;

        if (!mappingToSQL((***sc), "o.", ImageLevelMapping, ImageLevelMappingSize, cobj, sqlWhere4))
            return false;

        sqlWhere = sqlWhere1;

        if (sqlWhere2.length())
        {
            if (sqlWhere1.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere2;
        }

        if (sqlWhere3.length())
        {
            if (sqlWhere1.length() || sqlWhere2.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere3;
        }

        if (sqlWhere4.length())
        {
            if (sqlWhere1.length() || sqlWhere2.length() || sqlWhere3.length())
                sqlWhere += " and ";
            sqlWhere += sqlWhere4;
        }

        sorted = sortingToExamsSQL((***sc), qp, "p.", "s.", "ss.", "o.", cobj, sqlSort);

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_
                = "select s.uid, o.uid from object o, series ss, study s, patient p where o.fk_series=ss.recid and ss.fk_study=s.recid and s.fk_patient=p.recid and p.fk_storage="
                + std::to_string(storage_id);

            if (sqlWhere.length())
                sql_ += " and " + sqlWhere;

            if (sqlSort.length())
            {
                sql_ += " order by " + sqlSort;
            }
            else
            {
                sql_ += " order by o.recid desc";
            }

            _somiVLOG_DEBUG("Find object by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());

            _somiVLOG_DEBUG("Found %u db records", static_cast<unsigned int>(r.size()));
            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                const char* r_study_uid = r[i][0].c_str();
                const char* r_object_uid = r[i][1].c_str();

                result.emplace_back(r_study_uid, r_object_uid);
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::findWorkitemHandler(
    const deDicomQuery& qp, const somi::dsi::node& pattern, std::list<std::string>& result, bool& sorted, bool& matched)
{
    std::string sqlWhere, sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find workitem!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        matched = !hasDBUnmappedFields(WorklistPsqlMappedFields, cobj, "");

        if (!mappingToSQL((***sc), "w.", WorklistLevelMapping, WorklistLevelMappingSize, cobj, sqlWhere))
            return false;

        sorted = sortingToWorklistSQL((***sc), qp, "w.", cobj, sqlSort);

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            pqxx::work txn((***sc));

            std::string sql_ = "select w.uid from worklist w where w.fk_storage=" + std::to_string(storage_id);

            if (sqlWhere.length())
                sql_ += " and " + sqlWhere;

            if (sqlSort.length())
            {
                sql_ += " order by " + sqlSort;
            }
            else
            {
                // no user sorting, use default
                if (qp.size() == 0)
                    sorted = true;
                sql_ += " order by w.created desc";
            }

            _somiVLOG_DEBUG("Find worklist by : %s", sql_.c_str());

            pqxx::result r = txn.exec(sql_.c_str());
            for (pqxx::result::size_type i = 0; i != r.size(); ++i)
            {
                const char* curr_uid = r[i][0].c_str();
                result.push_back(curr_uid);
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

std::string SomiDatabasePgSQL::getSeriesStudyHandler(const std::string& uid)
{
    std::string s;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find study!");
        return s;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        pqxx::read_transaction rxn((***sc));

        pqxx::result r = rxn.exec(pqxx::prepped{ "search_series" }, pqxx::params{ uid, m_storageId });

        if (r.size())
        {
            const char* study_uid = r.begin().at(1).c_str();
            s = study_uid ? study_uid : "";
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return "";
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s_query = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s_query)
        {
            _somiVLOG_ERR("Query was: %s", s_query->query().c_str());
        }

        return "";
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return "";
    }
    return s;
}

std::string SomiDatabasePgSQL::getImageStudyHandler(const std::string& uid)
{
    std::string s;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find study!");
        return s;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        pqxx::read_transaction rxn((***sc));

        pqxx::result r = rxn.exec(pqxx::prepped{ "search_object" }, pqxx::params{ uid, m_storageId });

        if (r.size())
        {
            const char* study_uid = r.begin().at(1).c_str();
            s = study_uid ? study_uid : "";
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return "";
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s_query = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s_query)
        {
            _somiVLOG_ERR("Query was: %s", s_query->query().c_str());
        }

        return "";
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return "";
    }
    return s;
}

bool SomiDatabasePgSQL::removeObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add object");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(false, **sc);
        if (storage_id > 0)
        {
            int64_t study_id = getStudy(false, **sc, storage_id, cobj);
            if (study_id > 0)
            {
                int64_t series_id = getSeries(false, **sc, study_id, cobj);
                if (series_id > 0)
                {
                    int64_t object_id = -1;

                    object_id = getObject(false, **sc, series_id, cobj, dicom_size, other_size);

                    if (object_id > 0)
                    {
                        pqxx::work txn((***sc));

                        txn.exec(pqxx::prepped{ "delete_object" }, pqxx::params{ object_id });
                        txn.commit();
                    }
                    else
                    {
                        _somiVLOG_WARN("Object %" PRIi64 " not found", object_id);
                    }
                }
                else
                {
                    _somiVLOG_WARN("Failed to get series for study %" PRIi64, study_id);
                }
            }
            else
            {
                _somiVLOG_WARN("Failed to get patient for storage %" PRIi64, storage_id);
            }
        }
        else
        {
            _somiLOG_WARN("Storage not found");
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::addStudyHandler(const somi::dsi::node& obj)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add study");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t study_id = getStudy(true, **sc, storage_id, cobj);
            if (study_id > 0) {}
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::updateStudyHandler(const somi::dsi::node& obj, const somi::dsi::node* prev_obj)
{
    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        if (!isDbOpened())
        {
            _somiLOG_ERR("Database is not opened can't update study");
            return false;
        }

        somi::intl::dsi::node data_items, previous_items;

        data_items.attach(obj);
        data_items.initCS(
            true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);
        previous_items.attach(prev_obj ? *prev_obj : obj);
        previous_items.initCS(
            true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        std::string study_uid = data_items.findString(0x00020000d, "unknown");

        const int64_t storage_id = getStorage(false, **sc);
        _somiVLOG_INFO("Study %s, storage record id is %" PRId64, study_uid.c_str(), storage_id);
        if (storage_id <= 0)
        {
            _somiVLOG_ERR("Can not get storage, study %s", study_uid.c_str());
            return false;
        }

        // create patient and change patient_id for study's record
        const int64_t patient_record_id = getPatient(true, **sc, storage_id, data_items);
        _somiVLOG_INFO("Study %s, patient record id is %" PRId64, study_uid.c_str(), patient_record_id);
        if (patient_record_id <= 0)
        {
            _somiVLOG_ERR("Can not get patient, study %s", study_uid.c_str());
            return false;
        }

        const int64_t study_record_id = getStudy(false, **sc, storage_id, previous_items);
        _somiVLOG_INFO("Study %s, study record id is %" PRId64, study_uid.c_str(), study_record_id);
        if (study_record_id <= 0)
        {
            _somiVLOG_ERR("Can not get study, study %s", study_uid.c_str());
            return false;
        }

        _somiVLOG_INFO("Updating study %s ...", study_uid.c_str());
        updateStudy(**sc, study_record_id, patient_record_id, data_items);
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::holdStudyHandler(const std::string& uid, bool hold)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't hold study %s!", uid.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t id = -1;

            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select s.recid, s.is_onhold from study s, patient p, storage r where s.uid=$2 and r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid",
                pqxx::params{ storage_id, uid });

            if (!r.empty())
            {
                id = r.begin().at(0).as<int64_t>();
                bool is_onhold = r.begin().at(1).is_null() ? false : r.begin().at(1).as<bool>();

                if (is_onhold != hold)
                {
                    txn.exec("update study set is_onhold=$2 where recid=$1", pqxx::params{ id, hold });
                    txn.commit();
                }
            }
        }
        else
            return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::completeStudyHandler(const std::string& uid, uint64_t completeTime)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't complete study %s!", uid.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t id = -1;

            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select s.recid, s.completed from study s, patient p, storage r where s.uid=$2 and r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid",
                pqxx::params{ storage_id, uid });

            if (!r.empty())
            {
                id = r.begin().at(0).as<int64_t>();

                if (r.begin().at(1).is_null())
                {
                    uint64_t time_completed = completeTime ? completeTime : getTimeMilliseconds();

                    txn.exec(
                        "UPDATE study SET completed=$2 WHERE recid=$1", pqxx::params{ id, timestampWithZone(time_completed) });
                    txn.commit();
                }
            }
        }
        else
            return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::setStudyCompressedHandler(const std::string& uid, uint64_t finishTime)
{
    if (!isDbOpened())
    {
        _somiVLOG_ERR("Database is not opened can't set study %s compressed!", uid.c_str());
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t id = -1;

            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(
                "select s.recid, s.compressed from study s, patient p, storage r where s.uid=$2 and r.recid=$1 and p.fk_storage=r.recid and s.fk_patient=p.recid",
                pqxx::params{ storage_id, uid });

            if (!r.empty())
            {
                id = r.begin().at(0).as<int64_t>();

                uint64_t time_compressed = finishTime ? finishTime : getTimeMilliseconds();

                txn.exec(
                    "update study set compressed=$2 where recid=$1", pqxx::params{ id, timestampWithZone(time_compressed) });
                txn.commit();
            }
        }
        else
            return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::removeStudyHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't remove study!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            int64_t id = -1;

            pqxx::work txn((***sc));

            pqxx::result r = txn.exec(pqxx::prepped{ "find_study" }, pqxx::params{ storage_id, uid });

            if (r.begin() != r.end())
            {
                id = r.begin().at(0).as<int64_t>();

                txn.exec("delete from study where recid=$1", pqxx::params{ id });
                txn.commit();
            }
            else
                return false;
        }
        else
            return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::removeOldPatientsHandler()
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't remove old patients!");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        sc = getConnection();

        int64_t storage_id = getStorage(true, **sc);
        if (storage_id > 0)
        {
            // remove patients records older than 24h
            time_t border_time = time(nullptr) - 24 * 60 * 60;
            struct tm border_time_tm;

            char mbstr[100];
#ifdef HAVE_WINDOWS_H
            gmtime_s(&border_time_tm, &border_time);
            strftime(mbstr, sizeof(mbstr), "%FT%TZ", &border_time_tm);
#else
            strftime(mbstr, sizeof(mbstr), "%FT%TZ", gmtime_r(&border_time, &border_time_tm));
#endif

            pqxx::work txn((***sc));

            txn.exec(
                "delete from patient p where p.created < $2 and not exists (select 1 from study s where s.fk_patient = p.recid) and not exists (select 1 from visit v where v.fk_patient = p.recid) and p.fk_storage=$1",
                { storage_id, mbstr });
            txn.commit();
        }
        else
            return false;
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool SomiDatabasePgSQL::updateStudyRouteHandler(
    const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update study route info");
        return false;
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> sc;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj);
        cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

        sc = getConnection();

        int64_t storage_id = getStorage(false, **sc);
        if (storage_id > 0)
        {
            int64_t study_id = getStudy(false, **sc, storage_id, cobj);
            if (study_id > 0)
            {
                // update main routed status
                // use code block to isolate transaction
                {
                    pqxx::work txn((***sc));
                    txn.exec(pqxx::prepped{ "update_study_routed" }, pqxx::params{ study_id, study_routed_status });
                    txn.commit();
                }

                for (const auto& route : routes)
                {
                    getStudyRoute(true, **sc, study_id, cobj, route);
                }
            }
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        _somiVLOG_ERR("Broken connection: %s", e.what());

        if (sc)
            (**sc).close();

        return false;
    }
    catch (const pqxx::failure& e)
    {
        // // Catch-all for any other pqxx exceptions
        _somiVLOG_ERR("Error: %s", e.what());

        const pqxx::sql_error* s = dynamic_cast<const pqxx::sql_error*>(&e);
        if (s)
        {
            _somiVLOG_ERR("Query was: %s", s->query().c_str());
        }

        return false;
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

void SomiDatabasePgSQL::dumpCFindFields()
{
    std::string text = "Database supported C-Find fields:\n";

    text += "Patient:\n";
    for (unsigned int j = 0; j < PatientLevelMappingSize; j++)
    {
        DcmTag t(PatientLevelMapping[j].field_group,
            PatientLevelMapping[j].field_element,
            PatientLevelMapping[j].field_group == 0x7D73 ? "NS SOMI" : NULL);

        char buf[32];
        snprintf(buf, sizeof(buf) - 1, "(%04X,%04X)", t.getGroup(), t.getElement());

        text += std::string("\t") + buf + "\t" + t.getVRName() + "\t";
        text.append(t.getTagName());
        text += "\n";
    }

    text += "Study:\n";
    for (unsigned int j = 0; j < StudyLevelMappingSize; j++)
    {
        DcmTag t(StudyLevelMapping[j].field_group,
            StudyLevelMapping[j].field_element,
            StudyLevelMapping[j].field_group == 0x7D73 ? "NS SOMI" : NULL);

        char buf[32];
        snprintf(buf, sizeof(buf) - 1, "(%04X,%04X)", t.getGroup(), t.getElement());

        text += std::string("\t") + buf + "\t" + t.getVRName() + "\t";
        text.append(t.getTagName());
        text += "\n";
    }

    text += "Series:\n";
    for (unsigned int j = 0; j < SeriesLevelMappingSize; j++)
    {
        DcmTag t(SeriesLevelMapping[j].field_group,
            SeriesLevelMapping[j].field_element,
            SeriesLevelMapping[j].field_group == 0x7D73 ? "NS SOMI" : NULL);

        char buf[32];
        snprintf(buf, sizeof(buf) - 1, "(%04X,%04X)", t.getGroup(), t.getElement());

        text += std::string("\t") + buf + "\t" + t.getVRName() + "\t";
        text.append(t.getTagName());
        text += "\n";
    }

    text += "Instance:\n";
    for (unsigned int j = 0; j < ImageLevelMappingSize; j++)
    {
        DcmTag t(ImageLevelMapping[j].field_group,
            ImageLevelMapping[j].field_element,
            ImageLevelMapping[j].field_group == 0x7D73 ? "NS SOMI" : NULL);

        char buf[32];
        snprintf(buf, sizeof(buf) - 1, "(%04X,%04X)", t.getGroup(), t.getElement());

        text += std::string("\t") + buf + "\t" + t.getVRName() + "\t";
        text.append(t.getTagName());
        text += "\n";
    }

    _somiVLOG_WARN("Supported fields:\n%s\n", text.c_str());
}
