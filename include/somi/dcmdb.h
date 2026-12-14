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

/*
 * Note: NOVSYS generated
 */
#ifndef NSSOMI_DCMDB_H
#define NSSOMI_DCMDB_H

#include <somi/dcmqrdba.h>
#include <somi/dcmqrdbs.h>
#include <somi/enums.h>
#include <somi/logfactory.h>
#include <somi/dcmquery.h>
#include <somi/net/session.h>

#include <map>

/** types of query keys
 */
enum DB_KEY_TYPE
{
    /// unique key
    UNIQUE_KEY,
    /// required key
    REQUIRED_KEY,
    /// optional key
    OPTIONAL_KEY
};

/** types of worklist query keys
 */
enum DB_WKEY_TYPE
{
    /// matching key
    MATCHING_KEY,
    /// return key
    RETURN_KEY
};

/** types of database keys
 */
enum DB_KEY_CLASS
{
    /// a date entry
    DATE_CLASS,
    /// a time entry
    TIME_CLASS,
    /// a date/time entry
    DATETIME_CLASS,
    /// a UID entry
    UID_CLASS,
    /// a string entry
    STRING_CLASS,
    /// a modality in study entry (0008,0061) map to (0008,0060)
    MODALITY_CLASS,
    /// an entry not belonging to any other class
    OTHER_CLASS
};


/** Level Strings
 */

#define PATIENT_LEVEL_STRING "PATIENT"
#define STUDY_LEVEL_STRING "STUDY"
#define SERIE_LEVEL_STRING "SERIES"
#define IMAGE_LEVEL_STRING "IMAGE"

/*
** Maximum size of things to put in db records.
** Some values will have vm>1 thus these maximums are
** intended to leave enough space for most common uses.
*/
#define AE_MAX_LENGTH 128          /* Application Entity    */
#define AS_MAX_LENGTH 32           /* Age String            */
#define AT_MAX_LENGTH 32           /* Attribute Tag         */
#define CS_MAX_LENGTH 128          /* Code String           */
#define DA_MAX_LENGTH 80           /* Date                  */
#define DS_MAX_LENGTH 128          /* Decimal String        */
#define DT_MAX_LENGTH 208          /* Date Time             */
#define FL_MAX_LENGTH 32           /* FLoating point single */
#define FD_MAX_LENGTH 64           /* Floating point Double */
#define IS_MAX_LENGTH 96           /* Integer String        */
#define LO_MAX_LENGTH 64           /* Long String           */
#define LT_MAX_LENGTH 10240        /* Long Text             */
#define PN_MAX_LENGTH 64           /* Person Name           */
#define SH_MAX_LENGTH 16           /* Short String          */
#define SL_MAX_LENGTH 32           /* Signed Long           */
#define SS_MAX_LENGTH 16           /* Signed Short          */
#define ST_MAX_LENGTH 1024         /* Short Text            */
#define TM_MAX_LENGTH 128          /* Time                  */
#define UI_MAX_LENGTH 64           /* Unique Identifier     */
#define UL_MAX_LENGTH 32           /* Unsigned Long         */
#define US_MAX_LENGTH 16           /* Unsigned Short        */
#define CS_LABEL_MAX_LENGTH 16     /* Code String - Presentation Label */
#define DESCRIPTION_MAX_LENGTH 128 /* Not related to any particular DICOM attribute */

class SomiDcmDb : public DcmQueryRetrieveDatabaseHandle, public SomiLogger
{
public:
    SomiDcmDb(const std::string& storageName);

    ~SomiDcmDb() override;

    bool open(const somi::net::DicomSession& session);

    const std::string& getStorageName() const
    {
        return m_storageName;
    }

    OFCondition logCorruptedData(const char* imageFileName, DcmDataset* imageDataSet) override;

    OFCondition makeNewStoreFileName(
        const std::string& SOPClassUID, const std::string& SOPInstanceUID, std::string& newImageFileName) override;

    OFCondition storeRequest(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        std::unique_ptr<DcmFileFormat> dff,
        uint64_t dataSize,
        const somi::list& dataParams,
        bool& isNewImage,
        bool& isNewStudy,
        std::string& studyUID,
        std::string& objDescription) override;

    OFCondition upsCreateRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset) override;

    OFCondition upsUpdateRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset) override;

    OFCondition upsRetrieveRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset) override;

    OFCondition upsDeleteRequest(const std::string& SOPInstanceUID) override;

    OFCondition startUPSWorklistRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult) override;

    OFCondition nextUPSWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition cancelUPSWorklistRequest(DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition startFindRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult) override;

    OFCondition nextFindResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition cancelFindRequest(DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition startWorklistRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult) override;

    OFCondition nextWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition cancelWorklistRequest(DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition startMoveRequest(const char* SOPClassUID,
        DcmDataset& moveRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        std::unordered_map<std::string, std::unordered_map<std::string, int>>* SOPClassesAndTheirTransferSyntaxes,
        unsigned int nMaxRecordsInResult) override;

    OFCondition nextMoveResponse(somi::net::DicomSession& sopSession,
        std::string& SOPClassUID,
        std::string& TransferSyntaxUID,
        std::string& SOPInstanceUID,
        std::string& imageFileName,
        unsigned int* numberOfRemainingSubOperations,
        DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition cancelMoveRequest(DcmQueryRetrieveDatabaseStatus* status) override;

    OFCondition pruneInvalidRecords() override;

    OFCondition handleCommitmentRequest(DcmSequenceOfItems* list,
        DcmSequenceOfItems* successeded,
        DcmSequenceOfItems* failed,
        somi::list* studyList = NULL) override;

    void setDebugLevel(int debugLevel) override;

    void setIdentifierChecking(bool checkFind, bool checkMove) override;

    void setQueryLevel(DE_QUERY_LEVEL level)
    {
        queryLevel_ = level;
    }

    DE_QUERY_LEVEL getQueryLevel() const
    {
        return queryLevel_;
    }

    static std::string getAllowedMWLFields();

private:
    somi::net::DicomSession m_session;
    const std::string m_storageName;

    DE_QUERY_LEVEL queryLevel_;
    DB_QUERY_CLASS rootLevel_;

    std::vector<std::unique_ptr<somi::dsi::node>> m_result_records;
    unsigned int m_result_pos, m_result_query_offset;
    unsigned int m_result_limit, m_result_query_limit;

    bool m_doCheckFindIdentifier;
    bool m_doCheckMoveIdentifier;

    OFCondition testFindRequestList(
        const somi::dsi::node& findRequestList, DE_QUERY_LEVEL queryLevel, DE_QUERY_LEVEL infLevel, DE_QUERY_LEVEL lowestLevel);

    OFCondition testMoveRequestList(
        const somi::dsi::node& moveRequestList, DE_QUERY_LEVEL queryLevel, DE_QUERY_LEVEL infLevel, DE_QUERY_LEVEL lowestLevel);

    [[maybe_unused]] void makeResponseList(
        const somi::dsi::node& findRequestList, somi::dsi::node& findResponseList, const somi::dsi::node& record);

    OFCondition findHierarchicalCompare(const somi::dsi::node& findRequestList,
        const somi::dsi::node* record,
        DE_QUERY_LEVEL level,
        DE_QUERY_LEVEL infLevel,
        bool& match);

    OFCondition moveHierarchicalCompare(const somi::dsi::node& findRequestList,
        const somi::dsi::node& record,
        DE_QUERY_LEVEL level,
        DE_QUERY_LEVEL infLevel,
        bool& match);

    void reset();
};

#endif  // NSSOMI_DCMDB_H