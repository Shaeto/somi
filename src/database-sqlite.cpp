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

#include <somi/config.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofstd.h>

#include <dcmtk/dcmdata/dcvrdt.h>
#include <dcmtk/dcmdata/dcvrda.h>
#include <dcmtk/dcmdata/dcvrtm.h>

#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include "sqlite3x/sqlite3x.hpp"
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/strutil.h>
#include <somi/dcmquery.h>
#include <somi/dataobj.h>
#include <somi/database-sqlite.h>

#include <somi/xmlRead.h>

class SomiSharedSQLiteConnection : public deQListItem
{
public:
    SomiSharedSQLiteConnection()
    {
        Create();
        m_db_con = new sqlite3x::sqlite3_connection();
        m_timer = getUpTimeSeconds();
        m_inuse = false;
    }

    bool open(const std::string& db_path, bool sharedCache = false)
    {
        int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX;

        if (sharedCache)
        {
            flags |= SQLITE_OPEN_SHAREDCACHE;
        }

        if (!somi::fsutil::pathExists(db_path))
        {
            flags |= SQLITE_OPEN_CREATE;
        }

        m_db_con->open(db_path, flags);
        m_db_con->setbusytimeout(20000);
        if (flags & SQLITE_OPEN_CREATE)
        {
            m_db_con->executenonquery("PRAGMA journal_mode = MEMORY");
        }

        return true;
    }

    virtual ~SomiSharedSQLiteConnection()
    {
        for (const auto& i : m_commands)
        {
            if (i.second)
            {
                delete i.second;
            }
        }
        if (m_db_con)
        {
            delete m_db_con;
        }
    }

    uint64_t getTimeLastUsed() const
    {
        return m_timer;
    }

    void updateTimeLastUsed()
    {
        m_timer = getUpTimeSeconds();
    }

    bool isInUse() const
    {
        return m_inuse;
    }

    void Lock()
    {
        m_inuse = true;
    }

    void Unlock()
    {
        m_inuse = false;
    }

    sqlite3x::sqlite3_connection& operator*() const
    {
        return *m_db_con;
    }

    sqlite3x::sqlite3_command* get_prepared_command(const std::string& name, const std::string& stmt)
    {
        auto r = m_commands.find(name);
        if (r != m_commands.end())
        {
            r->second->reset();
            r->second->reset_bindings();

            return r->second;
        }
        sqlite3x::sqlite3_command* s = new sqlite3x::sqlite3_command(*m_db_con, stmt);
        m_commands.insert({ name, s });

        return s;
    }

protected:
private:
    sqlite3x::sqlite3_connection* m_db_con;
    uint64_t m_timer;
    volatile bool m_inuse;
    std::unordered_map<std::string, sqlite3x::sqlite3_command*> m_commands;
};

class NovsysSQLiteConnectionLocker
{
public:
    NovsysSQLiteConnectionLocker(SomiSharedSQLiteConnection* con)
    {
        m_con = con;
        m_con->Lock();
    }

    NovsysSQLiteConnectionLocker(const NovsysSQLiteConnectionLocker& that)
    {
        m_con = that.m_con;
    }

    virtual ~NovsysSQLiteConnectionLocker()
    {
        if (m_con)
        {
            m_con->Unlock();
        }
    }

    SomiSharedSQLiteConnection& operator*() const
    {
        return *m_con;
    }

private:
    SomiSharedSQLiteConnection* m_con;
};

class NovsysSQLiteConnectionPool : public SomiLogger
{
public:
    NovsysSQLiteConnectionPool(const std::string& db_path, int timeout = 150)
    {
        m_db_path = db_path;
        m_timeout = timeout;

        m_connections = new deQList();
        m_connections->Create();
    }

    virtual ~NovsysSQLiteConnectionPool()
    {
        delete m_connections;
    }

    NovsysSQLiteConnectionLocker getConnection([[maybe_unused]] bool create = false)
    {
        std::unique_lock locker(m_mutex);

        SomiSharedSQLiteConnection* con = reinterpret_cast<SomiSharedSQLiteConnection*>((m_connections->GetNewest()));

        while (con)
        {
            if (!con->isInUse())
            {
                m_connections->MakeNewest(con);
                con->updateTimeLastUsed();
                return NovsysSQLiteConnectionLocker(con);
            }
            con = reinterpret_cast<SomiSharedSQLiteConnection*>((con->GetOlderItem()));
        }
        con = new SomiSharedSQLiteConnection();
        _somiVLOG_DEBUG("Opening new connection to sqlite %s", m_db_path.c_str());

        if (!con->open(m_db_path))
        {
            throw sqlite3x::database_error("Failed to open database %s", m_db_path.c_str());
        }

        m_connections->Add(con);
        return NovsysSQLiteConnectionLocker(con);
    }

    void checkConnections()
    {
        std::unique_lock locker(m_mutex);

        SomiSharedSQLiteConnection* con = reinterpret_cast<SomiSharedSQLiteConnection*>((m_connections->GetNewest()));

        while (con)
        {
            SomiSharedSQLiteConnection* ncon = reinterpret_cast<SomiSharedSQLiteConnection*>((con->GetOlderItem()));

            if (con->isInUse())
            {
                con->updateTimeLastUsed();
            }
            else
            {
                if ((getUpTimeSeconds() - con->getTimeLastUsed()) >= m_timeout)
                {
                    _somiVLOG_INFO("Close outdated db connection %d", 0);
                    m_connections->Remove(con);
                    delete con;
                }
            }
            con = ncon;
        }
    }


protected:
private:
    std::mutex m_mutex;
    std::string m_db_path;
    unsigned int m_timeout;
    deQList* m_connections;
};

deDatabaseSQLite::deDatabaseSQLite(
    const std::string& storage_name, const std::string& database_config_file, const std::string& db_file_name)
: deDatabase(storage_name)
{
    m_strDBFileName = db_file_name;
    m_databaseFields = NULL;
    m_con_pool = NULL;
    m_strDBConfFileName = database_config_file;
}

deDatabaseSQLite::~deDatabaseSQLite()
{
    if (m_con_pool)
        delete m_con_pool;

    deSQLiteDatabaseField* field = m_databaseFields;
    while (field)
    {
        deSQLiteDatabaseField* field2 = field->next;
        delete field;
        field = field2;
    }
}

struct _databaseField
{
    deSQLiteDatabaseFieldType fieldType;
    const char* fieldName;
    unsigned int fieldIdx;
    bool isIndexed;
} def_databaseFields[] = { { dftDICOM, "D0008_0020", 0x00080020, true },
    { dftDICOM, "D0008_0030", 0x00080030, true },
    { dftDICOM, "D0008_0050", 0x00080050, true },
    { dftDICOM, "D0008_0060", 0x00080060, true },
    { dftDICOM, "D0008_0080", 0x00080080, true },
    { dftDICOM, "D0008_0090", 0x00080090, false },
    { dftDICOM, "D0008_1010", 0x00081010, true },
    { dftDICOM, "D0008_1030", 0x00081030, false },
    { dftDICOM, "D0010_0010", 0x00100010, true },
    { dftDICOM, "D0010_0020", 0x00100020, true },
    { dftDICOM, "D0010_0030", 0x00100030, false },
    { dftDICOM, "D0010_0040", 0x00100040, false },
    { dftDICOM, "D0010_1010", 0x00101010, false },
    { dftDICOM, "D0010_21b0", 0x001021b0, false },
    { dftDICOM, "D0010_4000", 0x00104000, false },
    { dftDICOM, "D0018_1030", 0x00181030, false },
    { dftDICOM, "D0020_0010", 0x00200010, false },
    { dftDICOM, "D0022_0003", 0x00220003, false },
    { dftDICOM, "D0032_0033", 0x00320033, false },
    { dftDICOM, "D0038_0010", 0x00380010, false } };

int def_databaseFieldsNum = sizeof(def_databaseFields) / sizeof(def_databaseFields[0]);

bool deDatabaseSQLite::readFields(const std::string& database_config_file)
{
    if (!database_config_file.length() || !OFStandard::fileExists(database_config_file))
    {
        _somiVLOG_WARN("Database config file '%s' does not exist!", database_config_file.c_str());

        return true;
    }

    XmlDocument doc(database_config_file.c_str());

    if (doc)
    {
        XmlNode root(doc);
        if (root && root.isName("databases"))
        {
            XmlNode dbnode = root.firstChild();

            while (dbnode)
            {
                if (dbnode.isName("database"))
                {
                    STD_NAMESPACE string name = dbnode.hasAttribute("name") ? dbnode.getAttribute("name") : "";
                    if (name == "studies")
                    {
                        XmlNode tblnode = dbnode.firstChild();

                        while (tblnode)
                        {
                            if (tblnode.isName("table"))
                            {
                                STD_NAMESPACE string name = tblnode.hasAttribute("name") ? tblnode.getAttribute("name") : "";
                                if (name == "studies")
                                {
                                    XmlNode fields = tblnode.getChildByName("fields");
                                    if (fields)
                                    {
                                        XmlNode field = fields.firstChild();

                                        while (field)
                                        {
                                            name = field.hasAttribute("name") ? field.getAttribute("name") : "";
                                            STD_NAMESPACE string type
                                                = field.hasAttribute("type") ? field.getAttribute("type") : "";
                                            STD_NAMESPACE string indexed
                                                = field.hasAttribute("indexed") ? field.getAttribute("indexed") : "";
                                            STD_NAMESPACE string str = field.getString();

                                            if (type == "dicom")
                                            {
                                                if (name.length())
                                                {
                                                    // param1 is dicom tag, parse it
                                                    unsigned int group = 0xffff;
                                                    unsigned int elem = 0xffff;

                                                    const char* dicomIdx = name.c_str();
                                                    if (sscanf(&(dicomIdx[1]), "%x_%x", &group, &elem) == 2)
                                                    {
                                                        deSQLiteDatabaseField* ptr = new deSQLiteDatabaseField();
                                                        ptr->fieldType = dftDICOM;
                                                        ptr->fieldName = name.c_str();
                                                        ptr->fieldIdx = (group << 16) | elem;
                                                        ptr->fieldCreated = false;

                                                        ptr->isIndexed = (indexed == "true");

                                                        ptr->next = m_databaseFields;
                                                        m_databaseFields = ptr;
                                                    }
                                                    else
                                                    {
                                                        _somiVLOG_ERR("Invalid database field name '%s'", name.c_str());
                                                    }
                                                }
                                                else
                                                {
                                                    _somiLOG_ERR("Wrong database field name==NULL");
                                                }
                                            }
                                            else
                                            {
                                                _somiVLOG_ERR("Wrong database field type=='%s'", type.c_str());
                                            }
                                            field = field.nextSibling();
                                        }
                                    }
                                }
                            }
                            tblnode = tblnode.nextSibling();
                        }
                    }
                }
                dbnode = dbnode.nextSibling();
            }
        }
    }
    else
    {
        _somiLOG_ERR("XML table not parsed successfully.");
        return false;
    }

    _somiLOG_INFO("Database fields are loaded");

    return true;
}

bool deDatabaseSQLite::open([[maybe_unused]] bool can_create)
{
    std::string query;

    m_con_pool = new NovsysSQLiteConnectionPool(m_strDBFileName);
    chainLog(m_con_pool);

    readFields(m_strDBConfFileName);

    try
    {
        _somiVLOG_INFO("SQLite engine is THREAD %s", sqlite3_threadsafe() ? "SAFE" : "UNSAFE");

        if (somi::fsutil::pathExists(m_strDBFileName))
        {
            _somiVLOG_INFO("Removing %s", m_strDBFileName.c_str());
            somi::fsutil::removeFileDir(m_strDBFileName);
        }

        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        //
        // STUDY TABLE
        //
        bool has_indexes = false;
        query
            = "create table studies (uid text unique, images INTEGER, dicom_size UNSIGNED BIG INT, other_size UNSIGNED BIG INT, created TIMESTAMP, modified TIMESTAMP, studydate TIMESTAMP, onhold TINYINT, routed TINYINT, commited TINYINT, completed TINYINT";

        deSQLiteDatabaseField* field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM)
            {
                query += ", " + field->fieldName;
                query += " text";
                if (field->isIndexed)
                {
                    has_indexes = true;
                }
            }
            field = field->next;
        }
        query += ");";
        (**sc).executenonquery(query.c_str());

        if (has_indexes)
        {
            // okay, now create indexes
            deSQLiteDatabaseField* field = m_databaseFields;
            while (field)
            {
                if (field->isIndexed)
                {
                    query = std::string("create index ") + field->fieldName + "_idx on studies (";
                    query += field->fieldName + ");";

                    (**sc).executenonquery(query.c_str());
                }
                field = field->next;
            }
        }
        // create default indexes
        query = std::string("create index routed_idx on studies (routed)");
        (**sc).executenonquery(query.c_str());

        query = std::string("create index commited_idx on studies (commited)");
        (**sc).executenonquery(query.c_str());

        query = std::string("create index onhold_idx on studies (onhold)");
        (**sc).executenonquery(query.c_str());

        query = std::string("create index comp_idx on studies (completed)");
        (**sc).executenonquery(query.c_str());

        query = std::string("PRAGMA synchronous = OFF");
        (**sc).executenonquery(query.c_str());

        query = "select * from studies limit 1";

        sqlite3x::sqlite3_command st(**sc, query.c_str());

        sqlite3x::sqlite3_cursor cur(st.executecursor());

        for (int col = cur.colcount() - 1; col >= 0; col--)
        {
            std::string colname = cur.getcolname(col);

            field = m_databaseFields;
            while (field)
            {
                if (field->fieldName == colname.c_str())
                {
                    field->fieldCreated = true;
                }

                field = field->next;
            }
        }

        unsigned int fnum = 0, fcreated = 0;

        field = m_databaseFields;
        while (field)
        {
            fnum++;

            if (field->fieldCreated)
                fcreated++;

            field = field->next;
        }
        _somiVLOG_INFO("Study table in %s is created, %u of %u fields", m_strDBFileName.c_str(), fcreated, fnum);

        //
        // WORKLIST TABLE
        //
        query = "create table worklist (created TIMESTAMP, modified TIMESTAMP,"
                "uid TEXT UNIQUE, "
                "study_uid TEXT, "
                "accession_number TEXT, "
                "modality TEXT, "
                "pat_id TEXT, "
                "pat_name TEXT, "
                "pat_birth_date TEXT, "
                "pat_birth_time TEXT, "
                "ref_phys TEXT, "
                "req_phys TEXT, "
                "req_proc_descr TEXT, "
                "sps_station_ae TEXT, "
                "sps_station_name TEXT, "
                "sps_perf_phys TEXT, "
                "sps_id TEXT, "
                "sps_descr TEXT, "
                "sps_start_date TEXT, "
                "sps_start_time TEXT, "
                "sps_start TEXT, "
                "sps_status TEXT)";

        (**sc).executenonquery(query.c_str());
        _somiVLOG_INFO("Worklist table in %s is created", m_strDBFileName.c_str());

        _somiVLOG_INFO("SQL database %s opened", m_strDBFileName.c_str());
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
        return false;
    }

    m_is_db_opened = true;

    return true;
}

bool deDatabaseSQLite::remove()
{
    return true;
}

#define get_tag_str(o_, sr_, n_, g, e)                   \
    if (o_.find(0x##g##e, tag_str))                      \
    {                                                    \
        sr_.bind(n_, tag_str.c_str(), tag_str.length()); \
    }                                                    \
    else                                                 \
    {                                                    \
        sr_.bind(n_);                                    \
    }
#define get_tag_date(o_, sr_, n_, g, e)                                                         \
    if (o_.find(0x##g##e, tag_str) && DcmDate::getOFDateFromString(tag_str, dicom_date).good()) \
    {                                                                                           \
        dicom_date.getISOFormattedDate(tag_str);                                                \
        sr_.bind(n_, tag_str.c_str(), tag_str.length());                                        \
        dicom_date_valid = true;                                                                \
    }                                                                                           \
    else                                                                                        \
    {                                                                                           \
        sr_.bind(n_);                                                                           \
        dicom_date_valid = false;                                                               \
    }
#define get_tag_time(o_, sr_, n_, g, e)                                                         \
    if (o_.find(0x##g##e, tag_str) && DcmTime::getOFTimeFromString(tag_str, dicom_time).good()) \
    {                                                                                           \
        dicom_time.getISOFormattedTime(tag_str);                                                \
        sr_.bind(n_, tag_str.c_str(), tag_str.length());                                        \
        dicom_time_valid = true;                                                                \
    }                                                                                           \
    else                                                                                        \
    {                                                                                           \
        sr_.bind(n_);                                                                           \
        dicom_time_valid = false;                                                               \
    }
#define get_tag_int(o_, sr_, n_, g, e) \
    if (o_.findis(0x##g##e, tag_int))  \
    {                                  \
        sr_.bind(n_, tag_int);         \
    }                                  \
    else                               \
    {                                  \
        sr_.bind(n_);                  \
    }

int64_t deDatabaseSQLite::getWorkitem(SomiSharedSQLiteConnection& db, const std::string& uid)
{
    sqlite3x::sqlite3_command* c = db.get_prepared_command("get_workitem", "select rowid from worklist where uid=?");

    c->bind(1, uid.c_str(), uid.length());

    sqlite3x::sqlite3_cursor cur(c->executecursor());

    if (cur.step())
    {
        int64_t rowid = cur.getint64(0);
        return rowid;
    }

    return -1;
}

int64_t deDatabaseSQLite::createWorkitem(SomiSharedSQLiteConnection& db, const std::string& uid, const somi::dsi::node& obj)
{
    sqlite3x::sqlite3_command* c = db.get_prepared_command("create_workitem",
        "insert into worklist (created, modified, uid, study_uid, "
        "accession_number, modality, pat_id, pat_name, pat_birth_date, pat_birth_time, "
        "ref_phys, req_phys, req_proc_descr, sps_station_ae, sps_station_name, sps_perf_phys, "
        "sps_id, sps_descr, sps_start_date, sps_start_time, sps_start, sps_status) values (datetime('now'), datetime('now'), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");

    const int workitem_col_uid = 1;
    const int workitem_col_study_uid = 2;
    const int workitem_col_accession_number = 3;
    const int workitem_col_modality = 4;
    const int workitem_col_pat_id = 5;
    const int workitem_col_pat_name = 6;
    const int workitem_col_pat_birth_date = 7;
    const int workitem_col_pat_birth_time = 8;
    const int workitem_col_ref_phys = 9;
    const int workitem_col_req_phys = 10;
    const int workitem_col_req_proc_descr = 11;
    const int workitem_col_sps_station_ae = 12;
    const int workitem_col_sps_station_name = 13;
    const int workitem_col_sps_perf_phys = 14;
    const int workitem_col_sps_id = 15;
    const int workitem_col_sps_descr = 16;
    const int workitem_col_sps_start_date = 17;
    const int workitem_col_sps_start_time = 18;
    const int workitem_col_sps_start = 19;
    const int workitem_col_sps_status = 20;

    std::string patname, patid;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = deDatabase::normalizeName(patname, " \t^", "^");
    patid = deDatabase::normalizeName(patid);

    bool dicom_date_valid, dicom_time_valid;
    OFDate dicom_date;
    OFTime dicom_time;
    std::string tag_str;

    c->bind(workitem_col_uid, uid.c_str(), uid.length());
    get_tag_str(obj, (*c), workitem_col_study_uid, 0020, 000d);
    get_tag_str(obj, (*c), workitem_col_accession_number, 0008, 0050);

    c->bind(workitem_col_pat_name, patname.c_str(), patname.length());
    c->bind(workitem_col_pat_id, patid.c_str(), patid.length());
    get_tag_date(obj, (*c), workitem_col_pat_birth_date, 0010, 0030);
    get_tag_time(obj, (*c), workitem_col_pat_birth_time, 0010, 0032);

    get_tag_str(obj, (*c), workitem_col_ref_phys, 0008, 0090);
    get_tag_str(obj, (*c), workitem_col_req_phys, 0032, 1032);
    get_tag_str(obj, (*c), workitem_col_req_proc_descr, 0032, 1060);

    std::string modality;

    somi::dsi::node *sched_seq = obj.findSubTag(0x00400100), *sched_seq_item = NULL;
    if (sched_seq)
    {
        sched_seq_item = sched_seq->findSubTag(0);
    }

    if (sched_seq_item)
    {
        modality = sched_seq_item->findString(0x00080060, "");
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_station_ae, 0040, 0001);

        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_station_name, 0040, 0010);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_perf_phys, 0040, 0006);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_id, 0040, 0009);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_descr, 0040, 0007);
        get_tag_date((*sched_seq_item), (*c), workitem_col_sps_start_date, 0040, 0002);
        get_tag_time((*sched_seq_item), (*c), workitem_col_sps_start_time, 0040, 0003);
        if (dicom_date_valid && dicom_time_valid)
        {
            OFDateTime sps_start(dicom_date, dicom_time);

            sps_start.getISOFormattedDateTime(tag_str);
            c->bind(workitem_col_sps_start, tag_str.c_str(), tag_str.length());
        }
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_status, 0040, 0020);
    }
    else
    {
        c->bind(workitem_col_sps_station_ae);
        c->bind(workitem_col_sps_station_name);
        c->bind(workitem_col_sps_perf_phys);
        c->bind(workitem_col_sps_id);
        c->bind(workitem_col_sps_descr);
        c->bind(workitem_col_sps_start_date);
        c->bind(workitem_col_sps_start_time);
        c->bind(workitem_col_sps_start);
        c->bind(workitem_col_sps_status);
    }
    c->bind(workitem_col_modality, modality.length() ? modality : obj.findString(0x00080060, ""));

    c->executenonquery();

    return (*db).insertid();
}

int64_t deDatabaseSQLite::updateWorkitem(SomiSharedSQLiteConnection& db, int64_t id, const somi::dsi::node& obj)
{
    sqlite3x::sqlite3_command* c = db.get_prepared_command("update_workitem",
        "update worklist set modified=datetime('now'), study_uid=?, "
        "accession_number=?, modality=?, pat_id=?, pat_name=?, pat_birth_date=?, pat_birth_time=?, "
        "ref_phys=?, req_phys=?, req_proc_descr=?, sps_station_ae=?, sps_station_name=?, sps_perf_phys=?, "
        "sps_id=?, sps_descr=?, sps_start_date=?, sps_start_time=?, sps_start=?, sps_status=? where rowid=?");

    const int workitem_col_study_uid = 1;
    const int workitem_col_accession_number = 2;
    const int workitem_col_modality = 3;
    const int workitem_col_pat_id = 4;
    const int workitem_col_pat_name = 5;
    const int workitem_col_pat_birth_date = 6;
    const int workitem_col_pat_birth_time = 7;
    const int workitem_col_ref_phys = 8;
    const int workitem_col_req_phys = 9;
    const int workitem_col_req_proc_descr = 10;
    const int workitem_col_sps_station_ae = 11;
    const int workitem_col_sps_station_name = 12;
    const int workitem_col_sps_perf_phys = 13;
    const int workitem_col_sps_id = 14;
    const int workitem_col_sps_descr = 15;
    const int workitem_col_sps_start_date = 16;
    const int workitem_col_sps_start_time = 17;
    const int workitem_col_sps_start = 18;
    const int workitem_col_sps_status = 19;
    const int workitem_col_rowid = 20;

    std::string patname, patid;

    obj.find(0x00100010, patname, "Unknown");
    obj.find(0x00100020, patid, "Unknown");

    patname = deDatabase::normalizeName(patname, " \t^", "^");
    patid = deDatabase::normalizeName(patid);

    bool dicom_date_valid, dicom_time_valid;
    OFDate dicom_date;
    OFTime dicom_time;
    std::string tag_str;

    get_tag_str(obj, (*c), workitem_col_study_uid, 0020, 000d);
    get_tag_str(obj, (*c), workitem_col_accession_number, 0008, 0050);

    c->bind(workitem_col_pat_name, patname.c_str(), patname.length());
    c->bind(workitem_col_pat_id, patid.c_str(), patid.length());
    get_tag_date(obj, (*c), workitem_col_pat_birth_date, 0010, 0030);
    get_tag_time(obj, (*c), workitem_col_pat_birth_time, 0010, 0032);

    get_tag_str(obj, (*c), workitem_col_ref_phys, 0008, 0090);
    get_tag_str(obj, (*c), workitem_col_req_phys, 0032, 1032);
    get_tag_str(obj, (*c), workitem_col_req_proc_descr, 0032, 1060);

    std::string modality;

    somi::dsi::node *sched_seq = obj.findSubTag(0x00400100), *sched_seq_item = NULL;
    if (sched_seq)
    {
        sched_seq_item = sched_seq->findSubTag(0);
    }

    if (sched_seq_item)
    {
        modality = sched_seq_item->findString(0x00080060, "");
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_station_ae, 0040, 0001);

        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_station_name, 0040, 0010);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_perf_phys, 0040, 0006);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_id, 0040, 0009);
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_descr, 0040, 0007);
        get_tag_date((*sched_seq_item), (*c), workitem_col_sps_start_date, 0040, 0002);
        get_tag_time((*sched_seq_item), (*c), workitem_col_sps_start_time, 0040, 0003);
        if (dicom_date_valid && dicom_time_valid)
        {
            OFDateTime sps_start(dicom_date, dicom_time);

            sps_start.getISOFormattedDateTime(tag_str);
            c->bind(workitem_col_sps_start, tag_str.c_str(), tag_str.length());
        }
        get_tag_str((*sched_seq_item), (*c), workitem_col_sps_status, 0040, 0020);
    }
    else
    {
        c->bind(workitem_col_sps_station_ae);
        c->bind(workitem_col_sps_station_name);
        c->bind(workitem_col_sps_perf_phys);
        c->bind(workitem_col_sps_id);
        c->bind(workitem_col_sps_descr);
        c->bind(workitem_col_sps_start_date);
        c->bind(workitem_col_sps_start_time);
        c->bind(workitem_col_sps_start);
        c->bind(workitem_col_sps_status);
    }
    c->bind(workitem_col_modality, modality.length() ? modality : obj.findString(0x00080060, ""));
    c->bind(workitem_col_rowid, (sqlite3x::int64_t) id);

    c->executenonquery();

    return id;
}

int64_t deDatabaseSQLite::getStudy(SomiSharedSQLiteConnection& db, const std::string& uid)
{
    sqlite3x::sqlite3_command* c = db.get_prepared_command("get_study", "select rowid from studies where uid=?");

    c->bind(1, uid.c_str(), uid.length());

    sqlite3x::sqlite3_cursor cur(c->executecursor());

    if (cur.step())
    {
        int64_t rowid = cur.getint64(0);
        return rowid;
    }

    return -1;
}

bool deDatabaseSQLite::addObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add object");
        return false;
    }

    std::string study_uid;

    obj.find(0x0020000d, study_uid, "UNKNOWN");
    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("add_object",
            "update studies set images=images+1, dicom_size=dicom_size+?, other_size=other_size+?, modified=datetime('now') where uid=?");
        c->bind(1, (sqlite3x::int64_t) dicom_size);
        c->bind(2, (sqlite3x::int64_t) other_size);
        c->bind(3, study_uid.c_str(), study_uid.length());
        c->executenonquery();
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::removeObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't remove object");
        return false;
    }

    std::string study_uid;

    obj.find(0x0020000d, study_uid, "UNKNOWN");
    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("del_object",
            "update studies set images=images-1, dicom_size=dicom_size-?, other_size=other_size-?, modified=datetime('now') where uid=?");
        c->bind(1, (sqlite3x::int64_t) dicom_size);
        c->bind(2, (sqlite3x::int64_t) other_size);
        c->bind(3, study_uid.c_str(), study_uid.length());
        c->executenonquery();
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::addStudyHandler(const somi::dsi::node& obj)
{
    return addStudy2(0, 0, 1, obj);
}

bool deDatabaseSQLite::addStudy2(int64_t dicom_size, int64_t other_size, unsigned int num_images, const somi::dsi::node& obj)
{
    std::string query;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add study");
        return false;
    }

    std::string study_uid;

    obj.find(0x0020000d, study_uid, "UNKNOWN");

    int images = num_images, onhold = obj.findi("onhold", 0, 6), routed = obj.findi("routed", 0, 6),
        commited = obj.findi("commit_status", 0, 13), completed = obj.findString("status", NULL, 6) == "COMPLETED";

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        if (getStudy(*sc, study_uid) > 0)
        {
            return true;
        }

        time_t studyNow = time(0);

        query
            = "insert into studies (uid, images, dicom_size, other_size, created, modified, studydate, onhold, routed, commited, completed";
        //... add custom fields
        deSQLiteDatabaseField* field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM && field->fieldCreated)
            {
                query += ", " + field->fieldName;
            }
            field = field->next;
        }

        query += ") values (?, ?, ?, ?, datetime(?, 'unixepoch'), datetime(?, 'unixepoch'), ?, ?, ?, ?, ?";
        field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM && field->fieldCreated)
            {
                query += ", ?";
            }
            field = field->next;
        }

        query += ")";

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("create_study", query);

        c->bind(1, study_uid.c_str(), study_uid.length());
        c->bind(2, images);
        c->bind(3, (sqlite3x::int64_t) dicom_size);
        c->bind(4, (sqlite3x::int64_t) other_size);
        c->bind(5, (sqlite3x::int64_t)(obj.findi64("created", studyNow)));
        c->bind(6, (sqlite3x::int64_t)(obj.findi64("modified", studyNow)));

        std::string study_date_time = "''";

        std::string study_date = obj.findString(DCM_StudyDate, "");
        std::string study_time = obj.findString(DCM_StudyTime, "");

        OFDate dicom_date;
        OFTime dicom_time;

        if (DcmDate::getOFDateFromString(study_date, dicom_date).good())
        {
            if (DcmTime::getOFTimeFromString(study_time, dicom_time).bad())
            {
                DcmTime::getOFTimeFromString("00:00:00", dicom_time);
            }
            OFDateTime study_dt(dicom_date, dicom_time);
            study_dt.getISOFormattedDateTime(study_date_time);
        }

        c->bind(7, study_date_time.c_str(), study_date_time.length());
        c->bind(8, onhold);
        c->bind(9, routed);
        c->bind(10, commited);
        c->bind(11, completed);

        int bind_col_idx = 12;
        field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM && field->fieldCreated)
            {
                std::string value;

                obj.find(field->fieldIdx, value);
                Uint16 i_field_group = (field->fieldIdx >> 16) & 0xffff;
                Uint16 i_field_element = field->fieldIdx & 0xffff;
                DcmTag tag(i_field_group, i_field_element);
                tag.lookupVRinDictionary();

                switch (tag.getVR().getEVR())
                {
                    case EVR_DA:
                    {
                        OFDate i_date;

                        if (i_date.setISOFormattedDate(value))
                        {
                            i_date.getISOFormattedDate(value);
                        }
                        else
                        {
                            value = "0000-00-00";
                        }
                    }
                    break;
                    case EVR_TM:
                    {
                        OFTime i_time;

                        if (i_time.setISOFormattedTime(value))
                        {
                            i_time.getISOFormattedTime(value);
                        }
                        else
                        {
                            value = "00:00:00";
                        }
                    }
                    break;
                    default:
                        break;
                }

                c->bind(bind_col_idx, value.c_str(), value.length());
                bind_col_idx++;
            }
            field = field->next;
        }

        c->executenonquery();
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::updateStudyHandler(const somi::dsi::node& obj, const somi::dsi::node* prev_obj)
{
    std::string query;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update study");
        return false;
    }

    std::string prev_study_uid, study_uid;

    obj.find(0x0020000d, study_uid, "UNKNOWN");
    if (prev_obj)
    {
        prev_obj->find(0x0020000d, prev_study_uid, "UNKNOWN");
    }

    if (!prev_study_uid.length())
        prev_study_uid = study_uid;

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        int64_t study_rowid = getStudy(*sc, prev_study_uid);
        if (study_rowid <= 0)
        {
            _somiVLOG_ERR("Can't update non-existing study %s", prev_study_uid.c_str());
            return false;
        }

        query = "update studies set uid=?, modified=datetime('now'), studydate=?, onhold=?, routed=?, commited=?, completed=?";
        //... add custom fields
        deSQLiteDatabaseField* field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM && field->fieldCreated)
            {
                query += ", " + field->fieldName + "=?";
            }
            field = field->next;
        }

        query += " where rowid=?";

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("update_study", query);

        c->bind(1, study_uid.c_str(), study_uid.length());

        std::string study_date_time = "''";

        std::string study_date = obj.findString(DCM_StudyDate, "");
        std::string study_time = obj.findString(DCM_StudyTime, "");

        OFDate dicom_date;
        OFTime dicom_time;

        if (DcmDate::getOFDateFromString(study_date, dicom_date).good())
        {
            if (DcmTime::getOFTimeFromString(study_time, dicom_time).bad())
            {
                DcmTime::getOFTimeFromString("00:00:00", dicom_time);
            }
            OFDateTime study_dt(dicom_date, dicom_time);
            study_dt.getISOFormattedDateTime(study_date_time);
        }

        c->bind(2, study_date_time.c_str(), study_date_time.length());
        c->bind(3, obj.findi("onhold", 0, 6));
        c->bind(4, obj.findi("routed", 0, 6));
        c->bind(5, obj.findi("commit_status", 0, 13));
        c->bind(6, obj.findString("status", NULL, 6) == "COMPLETED");

        int bind_col_idx = 7;
        field = m_databaseFields;
        while (field)
        {
            if (field->fieldType == dftDICOM && field->fieldCreated)
            {
                std::string value;

                obj.find(field->fieldIdx, value);
                Uint16 i_field_group = (field->fieldIdx >> 16) & 0xffff;
                Uint16 i_field_element = field->fieldIdx & 0xffff;
                DcmTag tag(i_field_group, i_field_element);
                tag.lookupVRinDictionary();

                switch (tag.getVR().getEVR())
                {
                    case EVR_DA:
                    {
                        OFDate i_date;

                        if (i_date.setISOFormattedDate(value))
                        {
                            i_date.getISOFormattedDate(value);
                        }
                        else
                        {
                            value = "0000-00-00";
                        }
                    }
                    break;
                    case EVR_TM:
                    {
                        OFTime i_time;

                        if (i_time.setISOFormattedTime(value))
                        {
                            i_time.getISOFormattedTime(value);
                        }
                        else
                        {
                            value = "00:00:00";
                        }
                    }
                    break;
                    default:
                        break;
                }

                c->bind(bind_col_idx, value.c_str(), value.length());
                bind_col_idx++;
            }
            field = field->next;
        }
        c->bind(bind_col_idx, (sqlite3x::int64_t) study_rowid);

        c->executenonquery();
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::holdStudyHandler(const std::string& uid, bool hold)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't change hold status");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("hold_study", "update studies set onhold=? where uid=?");
        c->bind(1, (int) hold ? 1 : 0);
        c->bind(2, uid.c_str(), uid.length());
        c->executenonquery();
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::completeStudyHandler(const std::string& uid, uint64_t completeTime)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't change complete status");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c
            = (*sc).get_prepared_command("complete_study", "update studies set completed=? where uid=?");
        c->bind(1, completeTime ? 1 : 0);
        c->bind(2, uid.c_str(), uid.length());
        c->executenonquery();
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::setStudyCompressedHandler([[maybe_unused]] const std::string& uid, [[maybe_unused]] uint64_t finishTime)
{
    return false;
}

bool deDatabaseSQLite::removeStudyHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't remove study");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("del_study", "delete from studies where uid=?");
        c->bind(1, uid.c_str(), uid.length());
        c->executenonquery();
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return true;
}

bool deDatabaseSQLite::isStudyExistsHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't check study");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        if (getStudy(*sc, uid) > 0)
        {
            return true;
        }
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return false;
}

bool deDatabaseSQLite::getStudySizeHandler(
    [[maybe_unused]] const std::string& study_uid, unsigned int& objects, uint64_t& dicom_size, uint64_t& other_size)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get number of studies");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command(
            "get_study_size", "select count(images), sum(dicom_size), sum(other_size) from studies");

        sqlite3x::sqlite3_cursor cur(c->executecursor());

        if (cur.step())
        {
            objects = cur.getint(0);
            dicom_size = cur.getint64(1);
            other_size = cur.getint64(2);
        }
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());

        return false;
    }

    return true;
}

unsigned long deDatabaseSQLite::getNumberOfStudiesHandler()
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get number of studies");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("get_num_studies", "select count(*) from studies");

        sqlite3x::sqlite3_cursor cur(c->executecursor());

        if (cur.step())
        {
            long n = cur.getint64(0);
            return (unsigned long) n;
        }
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return 0;
}

unsigned long deDatabaseSQLite::getNumberOfImagesHandler([[maybe_unused]] int64_t* other_size, [[maybe_unused]] int64_t* other_)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get number of images");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        sqlite3x::sqlite3_command* c = (*sc).get_prepared_command("get_num_images", "select sum(images) from studies");

        sqlite3x::sqlite3_cursor cur(c->executecursor());

        if (cur.step())
        {
            long n = cur.getint64(0);
            return (unsigned long) n;
        }
    }
    catch (sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s", ex.what());
    }

    return 0;
}

bool deDatabaseSQLite::updateStudyRouteHandler([[maybe_unused]] const somi::dsi::node& obj,
    [[maybe_unused]] unsigned int study_routed_status,
    [[maybe_unused]] const std::list<SomiStorageRouteParams>& routes)
{
    return false;
}

OFCondition deDatabaseSQLite::addWorkitemHandler(const std::string& uid, const somi::dsi::node& obj)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't add workitem");
        return EC_IllegalCall;
    }

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj).initCS();

        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        if (getWorkitem(*sc, uid) > 0)
        {
            return NET_EC_InvalidSOPInstanceUID;
        }

        int64_t workitem_id = createWorkitem(*sc, uid, cobj);
        if (workitem_id <= 0)
        {
            _somiVLOG_WARN("Workitem %s is not added", uid.c_str());
            return EC_ItemNotFound;
        }
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("SQLite exception: %s", ex.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition deDatabaseSQLite::updateWorkitemHandler(const std::string& uid, const somi::dsi::node& obj)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update workitem");
        return EC_IllegalCall;
    }

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(obj).initCS();

        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        int64_t workitem_id = getWorkitem(*sc, uid);
        if (workitem_id > 0)
        {
            if (updateWorkitem(*sc, workitem_id, cobj) <= 0)
                return EC_ItemNotFound;
        }
        else
        {
            _somiVLOG_WARN("Workitem %s is not found", uid.c_str());
            return NET_EC_InvalidSOPInstanceUID;
        }
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("SQLite exception: %s", ex.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition deDatabaseSQLite::removeWorkitemHandler(const std::string& uid)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't update workitem");
        return EC_IllegalCall;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        int64_t workitem_id = getWorkitem(*sc, uid);
        if (workitem_id > 0)
        {
            std::string sql_ = "delete from worklist where rowid=" + i64to_ostr(workitem_id);
            (**sc).executenonquery(sql_.c_str());
        }
        else
        {
            _somiVLOG_WARN("Workitem %s is not found", uid.c_str());
            return EC_ItemNotFound;
        }
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("SQLite exception: %s", ex.what());

        return EC_InternalError;
    }

    return EC_Normal;
}

bool deDatabaseSQLite::getOldestWorkitemHandler(unsigned int period, std::list<std::string>& uids, int limit)
{
    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't get oldest workitem!");
        return false;
    }

    try
    {
        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        std::string sql_ = "select uid from worklist";

        std::string where_;

        if (period)
        {
            where_ = "(sps_start IS NULL and created < datetime('now', '-" + u2ostr(period)
                + " seconds')) or (sps_start IS NOT NULL and sps_start < datetime('now', '-" + u2ostr(period) + " seconds'))";
        }

        if (where_.length())
        {
            sql_ += " where (" + where_ + ")";
        }

        sql_ += " order by created asc";

        if (limit > 0)
        {
            sql_ += " limit " + i2ostr(limit);
        }

        _somiVLOG_DEBUG("Select oldest workitem by : %s", sql_.c_str());

        sqlite3x::sqlite3_command st(**sc, sql_.c_str());
        sqlite3x::sqlite3_cursor cur(st.executecursor());

        while (cur.step())
        {
            uids.push_back(cur.getstring(0).c_str());
        }
    }
    catch (const std::exception& be)
    {
        _somiVLOG_ERR("Std exception: %s", be.what());

        return false;
    }

    return true;
}

bool deDatabaseSQLite::getConfigValueHandler([[maybe_unused]] const std::string& name, [[maybe_unused]] std::string& value)
{
    return false;
}

bool deDatabaseSQLite::setConfigValueHandler(
    [[maybe_unused]] const std::string& name, [[maybe_unused]] const std::string& value)
{
    return false;
}

bool deDatabaseSQLite::getOldestStudyHandler([[maybe_unused]] const std::list<unsigned int>& retention,
    [[maybe_unused]] std::list<std::string>& uids,
    [[maybe_unused]] int limit,
    [[maybe_unused]] int offset)
{
    return false;
}

bool deDatabaseSQLite::getUncompressedStudiesHandler([[maybe_unused]] std::list<std::string>& uids)
{
    return false;
}

bool deDatabaseSQLite::getUnfinishedStudyRoutesHandler(
    [[maybe_unused]] unsigned int for_last_sec, [[maybe_unused]] std::list<std::string>& uids)
{
    return false;
}

// FIND support methods
bool deDatabaseSQLite::findPatientHandler([[maybe_unused]] const deDicomQuery& qp,
    [[maybe_unused]] const somi::dsi::node& pattern,
    [[maybe_unused]] std::list<std::pair<std::string, std::string>>& result,
    [[maybe_unused]] bool& sorted,
    [[maybe_unused]] bool& matched)
{
    return false;
}

bool deDatabaseSQLite::findSeriesHandler([[maybe_unused]] const deDicomQuery& qp,
    [[maybe_unused]] const somi::dsi::node& pattern,
    [[maybe_unused]] std::list<std::pair<std::string, std::string>>& result,
    [[maybe_unused]] bool& sorted,
    [[maybe_unused]] bool& matched)
{
    return false;
}

bool deDatabaseSQLite::findImageHandler([[maybe_unused]] const deDicomQuery& qp,
    [[maybe_unused]] const somi::dsi::node& pattern,
    [[maybe_unused]] std::list<std::pair<std::string, std::string>>& result,
    [[maybe_unused]] bool& sorted,
    [[maybe_unused]] bool& matched)
{
    return false;
}

std::string deDatabaseSQLite::getImageStudyHandler([[maybe_unused]] const std::string& uid)
{
    return "";
}

bool deDatabaseSQLite::removeOldPatientsHandler()
{
    return false;
}

bool deDatabaseSQLite::getDocumentHandler(std::string urn, std::string& url)
{
    return false;
}

void deDatabaseSQLite::checkConnections()
{
    if (m_con_pool)
        m_con_pool->checkConnections();
}

bool deDatabaseSQLite::isDbConnected([[maybe_unused]] bool waitDb)
{
    return isDbOpened();
}

namespace database_sqlite
{
enum DB_MAPPING_FIELD_TYPE
{
    dmftText = 0,
    dmftDate,
    dmftTime,
    dmftDateTime,
    dmftInteger,
    dmftBool,
    dmftTextCSC  // text case sensitive compare
};

struct OBJECT_TO_DB_MAPPING
{
    std::string dbname;
    unsigned int field_group;
    unsigned int field_element;
    DB_MAPPING_FIELD_TYPE field_type;
    const char* path_str;
};

static const OBJECT_TO_DB_MAPPING StudyLevelMapping[] = { { "created", 0x7D73, 0x1030, dmftDateTime, "" },
    { "modified", 0x7D73, 0x1031, dmftDateTime, "" },
    { "completed", 0x7D73, 0x1034, dmftText, "" },
    { "onhold", 0x7D73, 0x1032, dmftBool, "" },
    { "uid", 0x0020, 0x000d, dmftText, "" },
    { "studydate", 0x0008, 0x0020, dmftDateTime, "" },
    { "images", 0x0020, 0x1208, dmftInteger, "" },
    { "size", 0x7D73, 0x1042, dmftInteger, "" } };
static size_t StudyLevelMappingSize = sizeof(StudyLevelMapping) / sizeof(OBJECT_TO_DB_MAPPING);

struct OBJECT_TO_DB_RECOGNIZED
{
    DB_MAPPING_FIELD_TYPE field_type;
    std::string field_name;
    OFVector<std::string> field_values;
    bool is_external;
};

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

struct OBJECT_TO_DB_MAPPING_AND_SIZE
{
    const OBJECT_TO_DB_MAPPING* m;
    size_t s;
};

const OBJECT_TO_DB_MAPPING_AND_SIZE ExamsSqlMappedFields[] = { { StudyLevelMapping, StudyLevelMappingSize }, { NULL, 0 } };

const OBJECT_TO_DB_MAPPING_AND_SIZE WorklistSqlMappedFields[]
    = { { WorklistLevelMapping, WorklistLevelMappingSize }, { NULL, 0 } };

}

using namespace database_sqlite;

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
    const database_sqlite::OBJECT_TO_DB_MAPPING_AND_SIZE* sqlMappedFields, const somi::dsi::node& obj, std::string path)
{
    for (unsigned int i = 0; i < obj.get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = obj.get_tag(i);
        if (!item)
        {
            return true;
        }

        if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
        {
            unsigned int seq_num_items = item->subitem->get_num_tags();

            for (unsigned int idx = 0; idx < seq_num_items; idx++)
            {
                somi::dsi::tag_item* tag_subitem = item->subitem->get_tag(idx);
                somi::dsi::node* seq_subitem = dsiTagItem2Object(tag_subitem);

                if (!seq_subitem)
                {
                    return true;
                }

                char f[256];
                std::string ttpath = path;
                ttpath.append(f,
                    snprintf(f,
                        sizeof(f),
                        "%s(%04X,%04X)[%d]",
                        (path.length() ? "." : ""),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        idx));
                if (hasDBUnmappedFields(sqlMappedFields, *seq_subitem, ttpath))
                {
                    return true;
                }
            }
        }
        else
        {
            bool knownField = false;

            unsigned int group = (item->name >> 16) & 0xffff, element = item->name & 0xffff;

            OFVector<std::string> values;

            obj.getStrings(item, values);

            if (values.size())
            {
                if (path.length())
                {
                    // we are in sequence, only path matching is possible
                    char f[256];
                    std::string ttpath = path;
                    ttpath.append(f, snprintf(f, sizeof(f), "%s(%04X,%04X)", (path.length() ? "." : ""), group, element));

                    for (size_t k = 0; sqlMappedFields[k].m; k++)
                    {
                        for (size_t m = 0; m < sqlMappedFields[k].s; m++)
                        {
                            if (sqlMappedFields[k].m[m].path_str && ttpath == sqlMappedFields[k].m[m].path_str)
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

                    for (size_t k = 0; sqlMappedFields[k].m; k++)
                    {
                        for (size_t m = 0; m < sqlMappedFields[k].s; m++)
                        {
                            if (sqlMappedFields[k].m[m].field_group || sqlMappedFields[k].m[m].field_element)
                            {
                                if (sqlMappedFields[k].m[m].field_group == group
                                    && sqlMappedFields[k].m[m].field_element == element)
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
        {
            // just to make sure, situation is not possible
            continue;
        }

        if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
        {
            unsigned int seq_num_items = item->subitem->get_num_tags();

            for (unsigned int idx = 0; idx < seq_num_items; idx++)
            {
                somi::dsi::tag_item* tag_subitem = item->subitem->get_tag(idx);
                somi::dsi::node* seq_subitem = dsiTagItem2Object(tag_subitem);

                if (!seq_subitem)
                {
                    continue;
                }

                char f[256];
                std::string ttpath = path;
                ttpath.append(f,
                    snprintf(f,
                        sizeof(f),
                        "%s(%04X,%04X)[%d]",
                        (path.length() ? "." : ""),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        idx));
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
                    ttpath.append(f, snprintf(f, sizeof(f), "%s(%04X,%04X)", (path.length() ? "." : ""), group, element));

                    for (size_t m = 0; m < mapping_size; m++)
                    {
                        if (mapping[m].path_str && ttpath == mapping[m].path_str)
                        {
                            obj_db_field.field_type = mapping[m].field_type;
                            obj_db_field.field_name = mapping[m].dbname;
                            obj_db_field.is_external = m >= StudyLevelMappingSize;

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
                                obj_db_field.is_external = m >= StudyLevelMappingSize;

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

static bool mappingToSQL(
    const OBJECT_TO_DB_MAPPING* mapping, size_t mapping_size, const somi::dsi::node& pattern, std::string& sql)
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

                                std::string strDate;

                                tag_sql += field_name;

                                if (!date.setISOFormattedDate(value.substr(1)))
                                    return false;

                                date.getISOFormattedDate(strDate);

                                tag_sql += std::string("<=") + "'" + strDate + "'";
                            }
                            else if (value[value.length() - 1] == '-')
                            {
                                OFDate date;

                                std::string strDate;

                                tag_sql += field_name;

                                if (!date.setISOFormattedDate(value.substr(0, value.length() - 1)))
                                    return false;

                                date.getISOFormattedDate(strDate);

                                tag_sql += std::string(">=") + "'" + strDate + "'";
                            }
                            else
                            {
                                size_t pos = value.find('-');
                                if (pos != std::string::npos)
                                {
                                    OFDate date1, date2;
                                    std::string strDate;

                                    tag_sql += "(" + field_name;

                                    if (!date2.setISOFormattedDate(value.substr(pos + 1)))
                                        return false;
                                    if (!date1.setISOFormattedDate(value.substr(0, pos)))
                                        return false;

                                    date1.getISOFormattedDate(strDate);

                                    tag_sql += std::string(">=") + "'" + strDate + "'" + " and ";

                                    date2.getISOFormattedDate(strDate);
                                    tag_sql += field_name + "<=" + "'" + strDate + "'" + ")";
                                }
                                else
                                {
                                    std::string strDate;
                                    OFDate date;

                                    if (!date.setISOFormattedDate(value))
                                        return false;

                                    date.getISOFormattedDate(strDate);
                                    tag_sql += field_name;
                                    tag_sql += std::string("=") + "'" + strDate + "'";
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

                                std::string strTime;
                                time.getISOFormattedTime(strTime);

                                tag_sql += std::string("<=") + "'" + strTime + "'";
                            }
                            else if (value[value.length() - 1] == '-')
                            {
                                OFTime time;

                                if (!time.setISOFormattedTime(value.substr(0, value.length() - 1)))
                                    return false;
                                tag_sql += field_name;

                                std::string strTime;
                                time.getISOFormattedTime(strTime);

                                tag_sql += std::string(">=") + "'" + strTime + "'";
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

                                    std::string strTime;
                                    time1.getISOFormattedTime(strTime);

                                    tag_sql += std::string(">=") + "'" + strTime + "'" + " and ";

                                    time2.getISOFormattedTime(strTime);

                                    tag_sql += field_name + "<=" + "'" + strTime + "'" + ")";
                                }
                                else
                                {
                                    OFTime time;

                                    if (!time.setISOFormattedTime(value))
                                        return false;

                                    tag_sql += field_name;

                                    std::string strTime;
                                    time.getISOFormattedTime(strTime);

                                    tag_sql += std::string("=") + "'" + strTime + "'";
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

                                tag_sql += std::string("<=") + "'" + epoch2utctime_str(date) + "'";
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

                                tag_sql += std::string(">=") + "'" + epoch2utctime_str(date) + "'";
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

                                    tag_sql += std::string(">=") + "'" + epoch2utctime_str(date1) + "'" + " and ";

                                    tag_sql += field_name + "<=" + "'" + epoch2utctime_str(date2) + "'" + ")";
                                }
                                else
                                {
                                    if (value.length() != 8)
                                    {
                                        time_t date;
                                        if (!dtvr2epoch(date, value))
                                        {
                                            somiVLOG_WARN("Failed to parse DT %s", value.c_str());
                                            return false;
                                        }

                                        tag_sql += field_name;

                                        tag_sql += std::string("=") + "'" + epoch2utctime_str(date) + "'";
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

                                        tag_sql += std::string(">=") + "'" + epoch2utctime_str(date1) + "'" + " and ";

                                        tag_sql += field_name + "<=" + "'" + epoch2utctime_str(date2) + "'" + ")";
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
                                tag_sql += "UPPER('" + value + "')";
                            }
                            else
                            {
                                tag_sql += "=";
                                tag_sql += "UPPER('" + value + "')";
                            }
                            break;
                        case dmftInteger:
                            removeWildcard(value);
                            tag_sql += field_name;
                            tag_sql += "=";
                            tag_sql += std::string("'") + value + "'";
                            break;
                        case dmftTextCSC:
                            tag_sql += field_name;

                            if (preparePatternMatch(value))
                            {
                                tag_sql += " LIKE ";
                                tag_sql += "'" + value + "'";
                            }
                            else
                            {
                                tag_sql += "=";
                                tag_sql += "'" + value + "'";
                            }
                            break;
                        case dmftBool:
                            tag_sql += field_name;
                            if (value.length() == 0 || value == "0")
                            {
                                tag_sql += "=0";
                            }
                            else
                            {
                                tag_sql += "<>0";
                            }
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

static int sortingToExamsSQL(const OBJECT_TO_DB_MAPPING* mapping,
    size_t mapping_size,
    const deDicomQuery& qp,
    [[maybe_unused]] const somi::dsi::node& pattern,
    std::string& sql)
{
    int r = 0;

    for (unsigned int i = 0; i < qp.size(); i++)
    {
        std::string field_name;
        const deDicomQuerySorti& qps = qp.at(i);

        if (!field_name.length())
        {
            for (unsigned int j = 0; j < mapping_size; j++)
            {
                unsigned int g = mapping[j].field_group;
                unsigned int e = mapping[j].field_element;

                if (g == 0x0002)
                {
                    switch (e)
                    {
                        case 0x0016:
                            g = 0x7D73;
                            e = 0x1036;
                            break;
                        case 0x0017:
                            g = 0x7D73;
                            e = 0x1037;
                            break;
                        case 0x0018:
                            g = 0x7D73;
                            e = 0x1038;
                            break;
                        default:
                            break;
                    }
                }
                if (qps.match(g, e, mapping[j].path_str))
                {
                    field_name = (std::string) mapping[j].dbname;
                    r |= 2;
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

static int sortingToWorklistSQL(const deDicomQuery& qp, [[maybe_unused]] const somi::dsi::node& pattern, std::string& sql)
{
    int r = 0;

    for (unsigned int i = 0; i < qp.size(); i++)
    {
        std::string field_name;
        const deDicomQuerySorti& qps = qp.at(i);

        for (unsigned int j = 0; j < WorklistLevelMappingSize; j++)
        {
            if (qps.match(WorklistLevelMapping[j].field_group,
                    WorklistLevelMapping[j].field_element,
                    WorklistLevelMapping[j].path_str))
            {
                field_name = (std::string) WorklistLevelMapping[j].dbname;
                r |= 1;
                break;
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

bool deDatabaseSQLite::findStudyHandler(const deDicomQuery& qp,
    const somi::dsi::node& pattern,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    std::string sqlWhere, sqlWhere1;
    std::string sqlSort;

    if (!isDbOpened())
    {
        somiLOG_ERR("Database is not opened can't find study!");
        return false;
    }

    int fnum = 0;
    deSQLiteDatabaseField* field = m_databaseFields;
    while (field)
    {
        if (field->fieldCreated && field->fieldType == dftDICOM)
            fnum++;

        field = field->next;
    }

    size_t my_db_fields_num = fnum + StudyLevelMappingSize;
    OBJECT_TO_DB_MAPPING* my_db_fields = new OBJECT_TO_DB_MAPPING[my_db_fields_num];

    for (unsigned int i = 0; i < StudyLevelMappingSize; i++)
    {
        my_db_fields[i] = StudyLevelMapping[i];
    }

    fnum = StudyLevelMappingSize;
    field = m_databaseFields;
    while (field)
    {
        if (field->fieldCreated && field->fieldType == dftDICOM)
        {
            my_db_fields[fnum].dbname = field->fieldName;
            my_db_fields[fnum].field_group = (field->fieldIdx >> 16) & 0xffff;
            my_db_fields[fnum].field_element = field->fieldIdx & 0xffff;
            DcmTag tag(my_db_fields[fnum].field_group, my_db_fields[fnum].field_element);
            tag.lookupVRinDictionary();

            switch (tag.getVR().getEVR())
            {
                case EVR_AE:
                case EVR_AS:
                case EVR_CS:
                case EVR_IS:
                case EVR_LO:
                case EVR_LT:
                case EVR_PN:
                case EVR_SH:
                case EVR_ST:
                case EVR_UR:
                case EVR_UT:
                    my_db_fields[fnum].field_type = dmftText;
                    break;
                case EVR_UL:
                case EVR_US:
                case EVR_SL:
                case EVR_SS:
                    my_db_fields[fnum].field_type = dmftInteger;
                    break;
                case EVR_DA:
                    my_db_fields[fnum].field_type = dmftDate;
                    break;
                case EVR_TM:
                    my_db_fields[fnum].field_type = dmftTime;
                    break;
                case EVR_DT:
                    my_db_fields[fnum].field_type = dmftDateTime;
                    break;
                default:
                    my_db_fields[fnum].field_type = dmftText;
            }

            my_db_fields[fnum].path_str = "";

            fnum++;
        }

        field = field->next;
    }

    std::string sql_;

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern).initCS();

        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        const OBJECT_TO_DB_MAPPING_AND_SIZE ExamsSqlMappedFields_[] = { { my_db_fields, my_db_fields_num }, { NULL, 0 } };

        matched = !hasDBUnmappedFields(ExamsSqlMappedFields_, cobj, "");

        if (!mappingToSQL(my_db_fields, my_db_fields_num, cobj, sqlWhere1))
            return false;

        sqlWhere = sqlWhere1;

        int srflag = sortingToExamsSQL(my_db_fields, my_db_fields_num, qp, cobj, sqlSort);
        sorted = srflag != 0;

        sql_ = "select uid from studies";

        if (sqlWhere.length())
            sql_ += " where " + sqlWhere;

        if (sqlSort.length())
        {
            sql_ += " order by " + sqlSort;
        }
        else
        {
            sql_ += " order by created desc";
        }

        _somiVLOG_DEBUG("Find study by : %s", sql_.c_str());

        sqlite3x::sqlite3_command st(**sc, sql_.c_str());
        sqlite3x::sqlite3_cursor cur(st.executecursor());

        while (cur.step())
        {
            result.emplace_back(cur.getstring(0).c_str(), "1");
        }
        _somiVLOG_DEBUG("Found %lu studies", result.size());
    }
    catch (STD_NAMESPACE exception& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s, on '%s'", ex.what(), sql_.c_str());

        if (my_db_fields)
            delete[] my_db_fields;

        return false;
    }

    if (my_db_fields)
        delete[] my_db_fields;

    return true;
}

bool deDatabaseSQLite::findWorkitemHandler(
    const deDicomQuery& qp, const somi::dsi::node& pattern, std::list<std::string>& result, bool& sorted, bool& matched)
{
    std::string sqlWhere, sqlSort;

    if (!isDbOpened())
    {
        _somiLOG_ERR("Database is not opened can't find workitem!");
        return false;
    }

    try
    {
        somi::intl::dsi::node cobj;
        cobj.attach(pattern).initCS();

        NovsysSQLiteConnectionLocker sc = m_con_pool->getConnection();

        matched = !hasDBUnmappedFields(WorklistSqlMappedFields, cobj, "");

        if (!mappingToSQL(WorklistLevelMapping, WorklistLevelMappingSize, cobj, sqlWhere))
            return false;

        sorted = sortingToWorklistSQL(qp, cobj, sqlSort);

        std::string sql_ = "select uid from worklist";

        if (sqlWhere.length())
            sql_ += " where " + sqlWhere;

        if (sqlSort.length())
        {
            sql_ += " order by " + sqlSort;
        }
        else
        {
            // no user sorting, use default
            if (qp.size() == 0)
                sorted = true;
            sql_ += " order by created desc";
        }

        _somiVLOG_DEBUG("Find worklist by : %s", sql_.c_str());

        sqlite3x::sqlite3_command st(**sc, sql_.c_str());

        sqlite3x::sqlite3_cursor cur(st.executecursor());

        while (cur.step())
        {
            std::string curr_uid = cur.getstring(0);

            result.push_back(curr_uid);
        }
    }
    catch (const sqlite3x::database_error& ex)
    {
        _somiVLOG_ERR("Std exception: %s", ex.what());

        return false;
    }

    return true;
}
