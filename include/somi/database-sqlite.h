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

#ifndef NSSOMI_DATABASE_SQLITE_H
#define NSSOMI_DATABASE_SQLITE_H

#include <somi/database.h>

class NovsysSharedSQLiteConnection;
class NovsysSQLiteConnectionPool;

enum SomiSQLiteDatabaseFieldType
{
    dftDICOM = 0,
    dftOther
};

struct SomiSQLiteDatabaseField
{
    SomiSQLiteDatabaseFieldType fieldType;
    std::string fieldName;
    unsigned int fieldIdx;
    bool isIndexed;
    bool fieldCreated;

    SomiSQLiteDatabaseField* next;

    SomiSQLiteDatabaseField()
    {
        next = NULL;
        isIndexed = false;
    }
};

class SomiDatabaseSQLite : public SomiDatabase
{
public:
    SomiDatabaseSQLite(
        const std::string& storage_name, const std::string& database_config_file, const std::string& db_file_name);
    ~SomiDatabaseSQLite() override;

    bool open(bool can_create) override;
    bool remove() override;

    bool addStudy2(int64_t dicom_size, int64_t other_size, unsigned int num_images, const somi::dsi::node& obj);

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
    unsigned long getNumberOfImagesHandler(int64_t* other_size, int64_t* other_) override;

    OFCondition addWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) override;
    OFCondition updateWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) override;
    OFCondition removeWorkitemHandler(const std::string& uid) override;
    bool getOldestWorkitemHandler(unsigned int period, std::list<std::string>& uids, int limit) override;

    bool updateStudyRouteHandler(
        const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes) override;

    bool getConfigValueHandler(const std::string& name, std::string& value) override;
    bool setConfigValueHandler(const std::string& name, const std::string& value) override;

    bool getOldestStudyHandler(const std::list<int>& retention, std::list<std::string>& uids, int limit, int offset) override;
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

    bool removeOldPatientsHandler() override;

    void checkConnections() override;
    bool isDbConnected(bool waitDb = true) override;

private:
    NovsysSQLiteConnectionPool* m_con_pool;
    SomiSQLiteDatabaseField* m_databaseFields;
    std::string m_strDBFileName;
    std::string m_strDBConfFileName;

    bool readFields(const std::string& database_config_file);

    int64_t getWorkitem(NovsysSharedSQLiteConnection& db, const std::string& uid);
    int64_t createWorkitem(NovsysSharedSQLiteConnection& db, const std::string& uid, const somi::dsi::node& obj);
    int64_t updateWorkitem(NovsysSharedSQLiteConnection& db, int64_t id, const somi::dsi::node& obj);
    int64_t getStudy(NovsysSharedSQLiteConnection& db, const std::string& uid);
};

#endif
