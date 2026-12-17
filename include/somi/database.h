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

#ifndef NSSOMI_DATABASE_H
#define NSSOMI_DATABASE_H

#include <cstdint>

#include <somi/logfactory.h>
#include <somi/intldsi.h>
#include <somi/storagebase.h>
#include <somi/documents/storage.h>

class deDicomQuery;

class SomiDatabase : public SomiLogger, public somi::document::Storage
{
public:
    SomiDatabase(const std::string& storageName);
    ~SomiDatabase() override;

    // we add new storage or check existing: initialize all required structures - add new folders, database records etc
    virtual bool open(bool can_create) = 0;
    // we remove storage: delete disk objects, database records etc
    virtual bool remove() = 0;

    bool addObject(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size);
    bool removeObject(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size);

    bool addStudy(const somi::dsi::node& obj);
    bool updateStudy(const somi::dsi::node& obj, const somi::dsi::node* prev_obj);
    bool removeStudy(const std::string& uid);

    bool holdStudy(const std::string& uid, bool hold);
    bool completeStudy(const std::string& uid, uint64_t completeTime);
    bool setStudyCompressed(const std::string& uid, uint64_t finishTime);

    bool updateStudyRoute(
        const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes);

    bool isStudyExists(const std::string& uid)
    {
        return isStudyExistsHandler(uid);
    }

    unsigned long getNumberOfStudies()
    {
        return getNumberOfStudiesHandler();
    }

    unsigned long getNumberOfImages(int64_t* dicom_size, int64_t* other_size)
    {
        return getNumberOfImagesHandler(dicom_size, other_size);
    }

    bool getStudySize(const std::string& study_uid, uint64_t& objects, uint64_t& dicom_size, uint64_t& other_size)
    {
        return getStudySizeHandler(study_uid, objects, dicom_size, other_size);
    }

    OFCondition addWorkitem(const std::string& uid, const somi::dsi::node& obj);
    OFCondition updateWorkitem(const std::string& uid, const somi::dsi::node& obj);
    OFCondition removeWorkitem(const std::string& uid);

    bool getConfigValue(const std::string& name, std::string& value);
    bool setConfigValue(const std::string& name, const std::string& value);

    bool getOldestStudy(const std::list<unsigned int>& retention, std::list<std::string>& uids, int limit, int offset)
    {
        return getOldestStudyHandler(retention, uids, limit, offset);
    }

    bool getUncompressedStudies(std::list<std::string>& uids)
    {
        return getUncompressedStudiesHandler(uids);
    }

    bool getUnfinishedStudyRoutes(unsigned int for_last_sec, std::list<std::string>& uids)
    {
        return getUnfinishedStudyRoutesHandler(for_last_sec, uids);
    }

    virtual bool isDbConnected(bool waitDb = true) = 0;

    virtual unsigned int checkConnectionsInterval() const
    {
        return 60;
    }
    virtual void checkConnections() = 0;

    // FIND support methods
    bool findPatient(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
    {
        return findPatientHandler(qp, pattern, result, sorted, matched);
    }

    bool findStudy(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
    {
        return findStudyHandler(qp, pattern, result, sorted, matched);
    }

    bool findSeries(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
    {
        return findSeriesHandler(qp, pattern, result, sorted, matched);
    }

    bool findImage(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
    {
        return findImageHandler(qp, pattern, result, sorted, matched);
    }

    bool findWorkitem(
        const deDicomQuery& qp, const somi::dsi::node& pattern, std::list<std::string>& result, bool& sorted, bool& matched)
    {
        return findWorkitemHandler(qp, pattern, result, sorted, matched);
    }

    bool getOldestWorkitem(unsigned int period, std::list<std::string>& uids, int limit)
    {
        return getOldestWorkitemHandler(period, uids, limit);
    }

    std::string getImageStudy(const std::string& uid)
    {
        return getImageStudyHandler(uid);
    }

    std::string getSeriesStudy(const std::string& uid)
    {
        return getSeriesStudyHandler(uid);
    }

    bool removeOldPatients()
    {
        return removeOldPatientsHandler();
    }

protected:
    std::string m_storageName;

    bool m_is_db_opened;

    virtual bool addObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size) = 0;
    virtual bool removeObjectHandler(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size) = 0;

    virtual bool addStudyHandler(const somi::dsi::node& obj) = 0;
    virtual bool updateStudyHandler(const somi::dsi::node& obj, const somi::dsi::node* prev_obj) = 0;
    virtual bool removeStudyHandler(const std::string& uid) = 0;

    virtual bool holdStudyHandler(const std::string& uid, bool hold) = 0;

    virtual bool completeStudyHandler(const std::string& uid, uint64_t completeTime) = 0;

    virtual bool setStudyCompressedHandler(const std::string& uid, uint64_t finishTime) = 0;

    virtual bool updateStudyRouteHandler(
        const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes)
        = 0;

    virtual bool isStudyExistsHandler(const std::string& uid) = 0;
    virtual unsigned long getNumberOfStudiesHandler() = 0;
    virtual unsigned long getNumberOfImagesHandler(int64_t* dicom_size, int64_t* other_size) = 0;

    virtual bool getStudySizeHandler(
        const std::string& study_uid, uint64_t& objects, uint64_t& dicom_size, uint64_t& other_size)
        = 0;

    virtual OFCondition addWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) = 0;
    virtual OFCondition updateWorkitemHandler(const std::string& uid, const somi::dsi::node& obj) = 0;
    virtual OFCondition removeWorkitemHandler(const std::string& uid) = 0;
    virtual bool getOldestWorkitemHandler(unsigned int period, std::list<std::string>& uids, int limit) = 0;

    virtual bool getConfigValueHandler(const std::string& name, std::string& value) = 0;
    virtual bool setConfigValueHandler(const std::string& name, const std::string& value) = 0;

    virtual bool getOldestStudyHandler(
        const std::list<unsigned int>& retention, std::list<std::string>& uids, int limit, int offset)
        = 0;
    virtual bool getUncompressedStudiesHandler(std::list<std::string>& uids) = 0;
    virtual bool getUnfinishedStudyRoutesHandler(unsigned int for_last_sec, std::list<std::string>& uids) = 0;

    // FIND support methods
    virtual bool findPatientHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;
    virtual bool findStudyHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;
    virtual bool findSeriesHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;
    virtual bool findImageHandler(const deDicomQuery& qp,
        const somi::dsi::node& pattern,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;
    virtual bool findWorkitemHandler(
        const deDicomQuery& qp, const somi::dsi::node& pattern, std::list<std::string>& result, bool& sorted, bool& matched)
        = 0;


    virtual std::string getImageStudyHandler(const std::string& uid) = 0;
    virtual std::string getSeriesStudyHandler(const std::string& uid) = 0;

    virtual bool removeOldPatientsHandler() = 0;

    bool isDbOpened() const
    {
        return m_is_db_opened;
    }

    // return database specific timestamp with time zone
    // tms is unix time in milliseconds
    virtual std::string timestampWithZone(uint64_t tms);

    static std::string normalizeName(const std::string& name, std::string delimiters = " \t^", const char* new_delim = NULL);

private:
};

#endif