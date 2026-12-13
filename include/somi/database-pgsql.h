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

#ifndef NSSOMI_DATABASE_PGSQL_H
#define NSSOMI_DATABASE_PGSQL_H

#include <somi/database.h>
#include <somi/data/pgsql.h>

#include <set>

// just for compatibility with old namespace
typedef SomiPgSQLConnection SomiSharedPGSQLConnection;

class SomiDatabasePgSQL : public SomiDatabase
{
public:
    SomiDatabasePgSQL(const std::string& storageName,
        SomiPgSQLConnectionPool& pool,
        std::string con_params);
    ~SomiDatabasePgSQL(void) override;

    bool open(bool can_create) override;
    bool remove() override;

protected:
    bool addObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size) override;
    bool removeObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size) override;

    bool addStudyHandler(const somi::dsi::node& obj) override;
    bool updateStudyHandler(const somi::dsi::node& obj, const somi::dsi::node* prev_obj) override;
    bool holdStudyHandler(const std::string& uid, bool hold) override;
    bool completeStudyHandler(const std::string& uid, uint64_t completeTime) override;
    bool setStudyCompressedHandler(const std::string& uid, uint64_t finishTime) override;

    bool removeStudyHandler(const std::string& uid) override;

    bool isStudyExistsHandler(const std::string& uid) override;

    bool getStudySizeHandler(
        const std::string& study_uid, unsigned int& objects, uint64_t& dicom_size, uint64_t& other_size) override;

    unsigned long getNumberOfStudiesHandler() override;
    unsigned long getNumberOfImagesHandler(int64_t* dicom_size, int64_t* other_size) override;

    bool updateStudyRouteHandler(
        const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes) override;

    OFCondition addWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) override;
    OFCondition updateWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) override;
    OFCondition removeWorkitemHandler(const std::string& uid) override;
    bool getOldestWorkitemHandler(unsigned int period, std::list<std::string>& uids, int limit) override;

    bool getConfigValueHandler(const std::string& name, std::string& value) override;
    bool setConfigValueHandler(const std::string& name, const std::string& value) override;

    bool getOldestStudyHandler(const std::list<unsigned int>& retention, std::list<std::string>& uids, int limit, int offset) override;
    bool getUncompressedStudiesHandler(std::list<std::string>& uids) override;
    bool getUnfinishedStudyRoutesHandler(unsigned int for_last_sec, std::list<std::string>& uids) override;

    // FIND support methods
    bool findPatientHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;
    bool findStudyHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;
    bool findSeriesHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;
    bool findImageHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;
    bool findWorkitemHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::string>& result,
        bool& sorted,
        bool& matched) override;

    std::string getImageStudyHandler(const std::string& uid) override;
    std::string getSeriesStudyHandler(const std::string& uid) override;

    bool removeOldPatientsHandler() override;

    void checkConnections() override;
    bool isDbConnected(bool waitDb = true) override;

    // require a connection from pool
    // can throw exception !!!
    std::unique_ptr<SomiPgSQLConnectionLocker> getConnection();

private:
    int64_t m_storageId;

    SomiPgSQLConnectionPool& m_con_pool;

    std::string m_con_params;

    int64_t getStorage(bool can_create, SomiSharedPGSQLConnection& db);
    int64_t getPatient(bool can_create, SomiSharedPGSQLConnection& db, int64_t storage_id, const somi::dsi::node& obj);
    int64_t updatePatient(SomiSharedPGSQLConnection& db, int64_t patient_id, const somi::dsi::node& obj);
    int64_t getStudy(bool can_create, SomiSharedPGSQLConnection& db, int64_t storage_id, const somi::dsi::node& obj);
    int64_t updateStudy(
        SomiSharedPGSQLConnection& db, int64_t study_record_id, int64_t patient_record_id, const somi::dsi::node& obj);
    int64_t getSeries(bool can_create, SomiSharedPGSQLConnection& db, int64_t study_id, const somi::dsi::node& obj);

    int64_t getObject(bool can_create,
        SomiSharedPGSQLConnection& db,
        int64_t series_id,
        const somi::dsi::node& obj,
        int64_t dicom_size,
        int64_t other_size);
    int64_t getWorkitem(SomiSharedPGSQLConnection& db, int64_t storage_id, const std::string& uid);
    int64_t createWorkitem(
        SomiSharedPGSQLConnection& db, int64_t storage_id, const std::string& uid, const somi::dsi::node& obj);
    int64_t updateWorkitem(SomiSharedPGSQLConnection& db, int64_t workitem_id, const somi::dsi::node& obj);

    int64_t getStudyRoute(bool can_create,
        SomiSharedPGSQLConnection& db,
        int64_t study_id,
        const somi::dsi::node& obj,
        const SomiStorageRouteParams& route);

    void updateSeriesContentMeta(
        SomiSharedPGSQLConnection& db, int64_t series_id, int delta_images, int64_t delta_dicom_size, int64_t delta_other_size);

    // dump to log all fields available for c-find search/sort
    void dumpCFindFields();
};

#endif
