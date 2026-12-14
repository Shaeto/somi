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

#include <dcmtk/ofstd/offname.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>
#include <somi/dicom/somitag.h>
#include <somi/utils/utils.h>
#include <somi/error.h>
#include <somi/storages.h>
#include <somi/dcmdb.h>
#include <somi/dsi.h>
#include <somi/utils/list.h>
#include <somi/utils/strutil.h>
#include <somi/utils/fmt.h>
#include <ctype.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcvrda.h>
#include <dcmtk/dcmdata/dcvrtm.h>
#include <dcmtk/ofstd/ofdate.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/oftime.h>
#include <dcmtk/ofstd/ofvector.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <somi/dataobj.h>
#include <somi/dcmqrdbs.h>
#include <somi/dcmquery.h>
#include <somi/enums.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/storagebase.h>
#include <filesystem>
#include <functional>
#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std::literals;

makeOFConditionConst(
    EC_QRLocalDatabaseError, OFM_dcmqrdb, EC_SOMI_QRLocalDatabaseError, OF_error, "DcmQR Local Database Error");

static int matchDate(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int matchTime(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int matchUID(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int matchStrings(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int matchModalities(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int matchOther(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

static int dbmatch(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt);

SomiDcmDb::SomiDcmDb(const std::string& storageName)
: m_storageName(storageName)
, queryLevel_(STUDY_LEVEL)
, rootLevel_(STUDY_ROOT)
, m_result_pos(0)
, m_result_query_offset(0)
, m_result_limit(0)
, m_result_query_limit(0)
, m_doCheckFindIdentifier(true)
, m_doCheckMoveIdentifier(true)
{
}

SomiDcmDb::~SomiDcmDb(void)
{
    reset();
}

void SomiDcmDb::reset()
{
    m_result_records.clear();

    m_result_pos = m_result_limit = 0;
    m_result_query_limit = m_result_query_offset = 0;

    queryLevel_ = STUDY_LEVEL;
}

bool SomiDcmDb::open(const somi::net::DicomSession& session)
{
    m_session = session;

    return true;
}

// database methods

OFCondition SomiDcmDb::logCorruptedData(const char* imageFileName, DcmDataset* imageDataSet)
{
    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    storage->saveBadFileForSupportTeam(imageFileName, imageDataSet);

    return EC_Normal;
}

OFCondition SomiDcmDb::makeNewStoreFileName(
    const std::string& SOPClassUID, [[maybe_unused]] const std::string& SOPInstanceUID, std::string& newImageFileName)
{
    OFFilenameCreator fnamecreator;
    std::string filename;
    char prefix[12];

    OFStringView m = dcmSOPClassUIDToModality(SOPClassUID);
    if (m.empty())
        m = "XX";
    snprintf(prefix, sizeof(prefix) - 1, "%.*s_", SOMI_FMT_SV(m));
    // unsigned int seed = fnamecreator.hashString(SOPInstanceUID);
    //      unsigned int seed = (unsigned int)time(NULL);
    unsigned int seed = static_cast<unsigned int>(rand());

    newImageFileName[0] = 0;  // return empty string in case of error

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    std::filesystem::path filePath = storage->getIncomingPath();

    if (!fnamecreator.makeFilename(seed, filePath.lexically_normal().c_str(), prefix, ".dcm", filename))
        return EC_QRLocalDatabaseError;

    newImageFileName = filename;

    return EC_Normal;
}

OFCondition SomiDcmDb::storeRequest(const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    std::unique_ptr<DcmFileFormat> dff,
    [[maybe_unused]] uint64_t dataSize,
    const somi::list& dataParams,
    bool& isNewImage,
    bool& isNewStudy,
    std::string& studyUID,
    std::string& objDescription)
{
    if (dff == nullptr)
    {
        _somiLOG_ERR("storeRequest failed, imageFileName==NULL and imageDataSet==NULL");
        return EC_IllegalParameter;
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    OFCondition cond = storage->newObject(m_session,
        std::make_unique<somi::data::object>(dff.release(), m_storageName.c_str(), true),
        dataParams,
        &isNewImage,
        &isNewStudy,
        &studyUID,
        &objDescription);

    if (cond.bad())
    {
        char buf[4096];
        snprintf(buf,
            sizeof(buf) - 1,
            "cannot register dataset SOP Class: '%s' SOP UID: '%s', %s",
            SOPClassUID.c_str(),
            SOPInstanceUID.c_str(),
            cond.text());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    return cond;
}

OFCondition SomiDcmDb::upsCreateRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset)
{
    if (!SOPInstanceUID.length())
    {
        return NET_EC_InvalidSOPInstanceUID;
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    somi::dsi::node dsi;
    dsi.createFromDataset(&upsDataset);

    // workaround, we have to remove move such tags
    // these breaks workitem N-GET because canWriteXfer failed on empty pixel data
    dsi.remove(0x7fe00010);

    return storage->createUPS(m_session, SOPInstanceUID, dsi);
}

OFCondition SomiDcmDb::upsRetrieveRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset)
{
    if (!SOPInstanceUID.length())
    {
        return NET_EC_InvalidSOPInstanceUID;
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    somi::dsi::node dsi;

    OFCondition cond = storage->retrieveUPS(m_session, SOPInstanceUID, dsi);

    if (cond.bad())
        return cond;

    if (dsi.copyToDataset(&upsDataset, NULL).bad())
    {
        char buf[1024];
        snprintf(buf, sizeof(buf) - 1, "failed to copy workitem %s:%s dataset", m_storageName.c_str(), SOPInstanceUID.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    return EC_Normal;
}

OFCondition SomiDcmDb::upsUpdateRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset)
{
    if (!SOPInstanceUID.length())
    {
        return NET_EC_InvalidSOPInstanceUID;
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    somi::dsi::node dsi;
    dsi.createFromDataset(&upsDataset);

    return storage->updateUPS(m_session, SOPInstanceUID, dsi);
}

OFCondition SomiDcmDb::upsDeleteRequest(const std::string& SOPInstanceUID)
{
    if (!SOPInstanceUID.length())
    {
        return NET_EC_InvalidSOPInstanceUID;
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());
        buf[sizeof(buf) - 1] = 0;

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    return storage->deleteUPS(m_session, SOPInstanceUID);
}

struct DB_FindAttr
{
    DcmTagKey tag;
    DE_QUERY_LEVEL level;
    DB_KEY_TYPE keyAttr;
    DB_KEY_CLASS keyClass;

    /* to passify some C++ compilers */
    DB_FindAttr(const DcmTagKey& t, DE_QUERY_LEVEL l, DB_KEY_TYPE kt, DB_KEY_CLASS kc)
    : tag(t)
    , level(l)
    , keyAttr(kt)
    , keyClass(kc)
    {
    }
};

static const DB_FindAttr TbFindAttr[] = { DB_FindAttr(DCM_PatientBirthDate, PATIENT_LEVEL, OPTIONAL_KEY, DATE_CLASS),
    DB_FindAttr(DCM_PatientSex, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientName, PATIENT_LEVEL, REQUIRED_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientID, PATIENT_LEVEL, UNIQUE_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientBirthTime, PATIENT_LEVEL, OPTIONAL_KEY, TIME_CLASS),
    DB_FindAttr(DCM_RETIRED_OtherPatientIDs, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_OtherPatientNames, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_EthnicGroups, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientComments, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NumberOfPatientRelatedStudies, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NumberOfPatientRelatedSeries, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NumberOfPatientRelatedInstances, PATIENT_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_StudyDate, STUDY_LEVEL, REQUIRED_KEY, DATE_CLASS),
    DB_FindAttr(DCM_StudyTime, STUDY_LEVEL, REQUIRED_KEY, TIME_CLASS),
    DB_FindAttr(DCM_StudyID, STUDY_LEVEL, REQUIRED_KEY, STRING_CLASS),
    DB_FindAttr(DCM_AccessionNumber, STUDY_LEVEL, REQUIRED_KEY, STRING_CLASS),
    DB_FindAttr(DCM_ReferringPhysicianName, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_StudyDescription, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NameOfPhysiciansReadingStudy, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_StudyInstanceUID, STUDY_LEVEL, UNIQUE_KEY, UID_CLASS),
    DB_FindAttr(DCM_RETIRED_OtherStudyNumbers, STUDY_LEVEL, OPTIONAL_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_AdmittingDiagnosesDescription, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientAge, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientSize, STUDY_LEVEL, OPTIONAL_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_PatientWeight, STUDY_LEVEL, OPTIONAL_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_Occupation, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_AdditionalPatientHistory, STUDY_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NumberOfStudyRelatedSeries, STUDY_LEVEL, OPTIONAL_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_NumberOfStudyRelatedInstances, STUDY_LEVEL, OPTIONAL_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_Modality, STUDY_LEVEL, OPTIONAL_KEY, MODALITY_CLASS),
    DB_FindAttr(DCM_ModalitiesInStudy, STUDY_LEVEL, OPTIONAL_KEY, MODALITY_CLASS),

    // series level attributes
    DB_FindAttr(DCM_SeriesNumber, SERIE_LEVEL, REQUIRED_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_SeriesInstanceUID, SERIE_LEVEL, UNIQUE_KEY, UID_CLASS),
    DB_FindAttr(DCM_Modality, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_InstitutionName, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_StationName, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_BodyPartExamined, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_ProtocolName, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_SeriesDate, SERIE_LEVEL, OPTIONAL_KEY, DATE_CLASS),
    DB_FindAttr(DCM_SeriesTime, SERIE_LEVEL, OPTIONAL_KEY, TIME_CLASS),
    DB_FindAttr(DCM_SeriesDescription, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_PatientPosition, SERIE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_FrameOfReferenceUID, SERIE_LEVEL, OPTIONAL_KEY, UID_CLASS),

    // image level attributes
    DB_FindAttr(DCM_InstanceNumber, IMAGE_LEVEL, REQUIRED_KEY, OTHER_CLASS),
    DB_FindAttr(DCM_SOPInstanceUID, IMAGE_LEVEL, UNIQUE_KEY, UID_CLASS),
    DB_FindAttr(DCM_SOPClassUID, IMAGE_LEVEL, OPTIONAL_KEY, UID_CLASS),
    DB_FindAttr(DCM_ImageType, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_AcquisitionNumber, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_ImagePositionPatient, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_ImageOrientationPatient, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_SliceLocation, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_NumberOfFrames, IMAGE_LEVEL, OPTIONAL_KEY, STRING_CLASS),
    DB_FindAttr(DCM_AcquisitionDate, IMAGE_LEVEL, OPTIONAL_KEY, DATE_CLASS)

};

/**** The NbFindAttr variable contains the length of the TbFindAttr table
***/

static int NbFindAttr = ((sizeof(TbFindAttr)) / (sizeof(TbFindAttr[0])));

static OFCondition DB_GetTagAttr(DcmTagKey tag, const DB_FindAttr** attr)
{
    int i;

    for (i = 0; i < NbFindAttr; i++)
        if (TbFindAttr[i].tag == tag)
            break;

    if (i < NbFindAttr)
    {
        *attr = &TbFindAttr[i];
        return (EC_Normal);
    }
    else
        return (EC_QRLocalDatabaseError);
}

/*******************
 *    Is the specified tag supported
 */

static int DB_TagSupported(DcmTagKey tag)
{
    int i;

    for (i = 0; i < NbFindAttr; i++)
        if (TbFindAttr[i].tag == tag)
            return (true);

    return (false);
}

/*******************
 *    Get UID tag of a specified level
 */

static OFCondition DB_GetUIDTag(DE_QUERY_LEVEL level, DcmTagKey* tag)
{
    int i;

    for (i = 0; i < NbFindAttr; i++)
        if ((TbFindAttr[i].level == level) && (TbFindAttr[i].keyAttr == UNIQUE_KEY))
            break;

    if (i < NbFindAttr)
    {
        *tag = TbFindAttr[i].tag;
        return (EC_Normal);
    }
    else
        return (EC_QRLocalDatabaseError);
}

/*******************
 *    Get tag level of a specified tag
 */

static OFCondition DB_GetTagLevel(DcmTagKey tag, DE_QUERY_LEVEL* level)
{
    int i;

    for (i = 0; i < NbFindAttr; i++)
        if (TbFindAttr[i].tag == tag)
            break;

    if (i < NbFindAttr)
    {
        *level = TbFindAttr[i].level;
        return (EC_Normal);
    }
    else
        return (EC_QRLocalDatabaseError);
}

static OFCondition DB_GetNameAttr(unsigned int name, const DB_FindAttr** attr)
{
    return DB_GetTagAttr(DcmTagKey(static_cast<uint16_t>((name >> 16) & 0xffff), static_cast<uint16_t>(name & 0xffff)), attr);
}

/*******************
 *    Get tag key attribute of a specified tag
 */

static OFCondition DB_GetTagKeyClass(DcmTagKey tag, DB_KEY_CLASS* keyAttr)
{
    int i;

    for (i = 0; i < NbFindAttr; i++)
        if (TbFindAttr[i].tag == tag)
            break;

    if (i < NbFindAttr)
    {
        *keyAttr = TbFindAttr[i].keyClass;
        return (EC_Normal);
    }
    else
        return (EC_QRLocalDatabaseError);
}

/*******************
 *    Matches two strings
 */

static bool DB_StringUnify(const char* pmod, const char* pstr)
{
    if (*pmod == '\0')
        return (*pstr == '\0');

    if ((*pmod == '?' && *pstr != '\0') || toupper(*pmod) == toupper(*pstr))
        return (DB_StringUnify(pmod + 1, pstr + 1));

    if (*pmod == '*')
    {
        bool uni;
        if (*(pmod + 1) == '\0')
            return (true);
        while (((uni = DB_StringUnify(pmod + 1, pstr)) == false) && (*pstr != '\0'))
            pstr++;
        return (uni);
    }
    else if (toupper(*pmod) != toupper(*pstr))
        return (false);
    return false;
}

static bool DB_StringNoCaseCompare(const std::string& pmod, const std::string& pstr)
{
    if (pmod.length() != pstr.length())
        return false;

    for (size_t i = pmod.length(); i > 0; i--)
    {
        if (toupper(pmod[i - 1]) != toupper(pstr[i - 1]))
            return false;
    }

    return true;
}

/************
**      Create the response list in specified handle,
**      using informations found in an index record.
**      Old response list is supposed freed
**/

void SomiDcmDb::makeResponseList(
    const somi::dsi::node& findRequestList, somi::dsi::node& findResponseList, const somi::dsi::node& record)
{
    /*** For each element in Request identifier
     **/

    findResponseList.clear();
    findResponseList.copy(record, &findRequestList, true);
}

/************
**      Test a Find Request List
**      Returns EC_Normal if ok, else returns DcmQRIndexDatabaseError
*/

OFCondition SomiDcmDb::testFindRequestList(
    const somi::dsi::node& findRequestList, DE_QUERY_LEVEL queryLevel, DE_QUERY_LEVEL infLevel, DE_QUERY_LEVEL lowestLevel)
{
    int level;

    /**** Query level must be at least the infLevel
    ***/

    if (queryLevel < infLevel)
    {
        _somiVLOG_ERR("Level incompatible with Information Model (level %d)", queryLevel);
        return EC_QRLocalDatabaseError;
    }

    if (queryLevel > lowestLevel)
    {
        _somiVLOG_ERR("Level incompatible with Information Model (level %d)", queryLevel);
        return EC_QRLocalDatabaseError;
    }

    for (level = PATIENT_LEVEL; level <= IMAGE_LEVEL; level++)
    {
        /**** Manage exception due to StudyRoot Information Model :
        **** In this information model, queries may include Patient attributes
        **** but only if they are made at the study level
        ***/

        if ((level == PATIENT_LEVEL) && (infLevel == STUDY_LEVEL))
        {
            /** In Study Root Information Model, accept only Patient Tags
            ** if the Query Level is the Study level
            */

            int atLeastOneKeyFound = false;
            for (unsigned int i = 0; i < findRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                DB_GetNameAttr(findRequestList.get_tag(i)->name, &XTag);
                if (!XTag || XTag->level != level)
                    continue;
                atLeastOneKeyFound = true;
            }
            if (atLeastOneKeyFound && (queryLevel != STUDY_LEVEL))
            {
#if 0  // disable it for now
                _somiVLOG_ERR("Key found in Study Root Information Model (level %d)", level);
                return EC_QRLocalDatabaseError;
#endif
            }
        }

        /**** If current level is above the QueryLevel
        ***/

        else if (level < queryLevel)
        {
            /** For this level, only unique keys are allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that only unique key attr are provided
            */

            int uniqueKeyFound = false;
            for (unsigned int i = 0; i < findRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                const somi::dsi::tag_item* DTag = findRequestList.get_tag(i);

                DB_GetNameAttr(DTag->name, &XTag);
                if (!XTag || XTag->level != level)
                    continue;
                if (XTag->keyAttr != UNIQUE_KEY)
                {
                    if (DTag->len != 0)
                    {
                        _somiVLOG_ERR("Non Unique Key %s found (level %d)", XTag->tag.toString().c_str(), level);
                        return EC_QRLocalDatabaseError;
                    }
                }
                else if (uniqueKeyFound)
                {
                    _somiVLOG_ERR("More than one Unique Key (%s) found (level %d)", XTag->tag.toString().c_str(), level);
                    return EC_QRLocalDatabaseError;
                }
                else
                    uniqueKeyFound = true;
            }
            if (!uniqueKeyFound)
            {
                _somiVLOG_ERR("No Key found at query level (level %d)", level);
                return EC_QRLocalDatabaseError;
            }
        }

        /**** If current level is the QueryLevel
        ***/

        else if (level == queryLevel)
        {
            /** For this level, all keys are allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that at least one key is provided
            */

            int atLeastOneKeyFound = false;
            for (unsigned int i = 0; i < findRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                DB_GetNameAttr(findRequestList.get_tag(i)->name, &XTag);
                if (!XTag || XTag->level != level)
                    continue;
                atLeastOneKeyFound = true;
            }
            if (!atLeastOneKeyFound)
            {
#if 0  // allow wildcard request on the query level
                _somiVLOG_ERR("No Key found at query level (level %d)", level);
                return EC_QRLocalDatabaseError;
#endif
            }
        }

        /**** If current level beyond the QueryLevel
        ***/

        else  // очевидно что if (level > queryLevel)
        {
            /** For this level, no key is allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that no key is provided
            */

            int atLeastOneKeyFound = false;
            for (unsigned int i = 0; i < findRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                DB_GetNameAttr(findRequestList.get_tag(i)->name, &XTag);
                if (!XTag || XTag->level != level)
                    continue;
                atLeastOneKeyFound = true;
            }
            if (atLeastOneKeyFound)
            {
#if 0  // allow filters on the level beyond query level... why ?
                _somiVLOG_ERR("Key found beyond query level (level %d)", level);
                return EC_QRLocalDatabaseError;
#endif
            }
        }
    }
    return EC_Normal;
}

/************
**      Test a Find Request List
**      Returns EC_Normal if ok, else returns DcmQRIndexDatabaseError
*/

OFCondition SomiDcmDb::testMoveRequestList(
    const somi::dsi::node& moveRequestList, DE_QUERY_LEVEL queryLevel, DE_QUERY_LEVEL infLevel, DE_QUERY_LEVEL lowestLevel)
{
    int level;

    /**** Query level must be at least the infLevel
    ***/

    if (queryLevel < infLevel)
    {
        char msg[256];
        snprintf(msg, sizeof(msg) - 1, "Level incompatible with Information Model (level %d)", queryLevel);
        msg[sizeof(msg) - 1] = 0;

        return makeOFCondition(OFM_dcmqrdb, EC_SOMI_QRLevelIncompatibility, OF_error, msg);
    }

    if (queryLevel > lowestLevel)
    {
        char msg[256];
        snprintf(msg, sizeof(msg) - 1, "Level incompatible with Information Model (level %d)", queryLevel);
        msg[sizeof(msg) - 1] = 0;

        return makeOFCondition(OFM_dcmqrdb, EC_SOMI_QRLevelIncompatibility, OF_error, msg);
    }

    for (level = PATIENT_LEVEL; level <= IMAGE_LEVEL; level++)
    {
        /**** If current level is above the QueryLevel
        ***/

        if (level < queryLevel)
        {
            /** For this level, only unique keys are allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that only unique key attr are provided
            */

            int uniqueKeyFound = false;
            for (unsigned int i = 0; i < moveRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                const somi::dsi::tag_item* dsi_xtag = moveRequestList.get_tag(i);

                DB_GetNameAttr(dsi_xtag->name, &XTag);
                if (!XTag || XTag->level != level)
                    continue;
                if (dsi_xtag->len)
                {
                    if (XTag->keyAttr != UNIQUE_KEY)
                    {
                        char msg[256];
                        snprintf(msg, sizeof(msg) - 1, "Non Unique Key found (level %d)", level);
                        msg[sizeof(msg) - 1] = 0;

                        return makeOFCondition(OFM_dcmqrdb, EC_SOMI_NonUnqueKeyFound, OF_error, msg);
                    }
                    else if (uniqueKeyFound)
                    {
                        char msg[256];
                        snprintf(msg, sizeof(msg) - 1, "More than one Unique Key found (level %d)", level);
                        msg[sizeof(msg) - 1] = 0;

                        return makeOFCondition(OFM_dcmqrdb, EC_SOMI_MoreThanOneUnqueKeysFound, OF_error, msg);
                    }
                    else
                        uniqueKeyFound = true;
                }
            }
        }

        /**** If current level is the QueryLevel
        ***/

        else if (level == queryLevel)
        {
            /** For this level, all keys are allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that at least one key is provided
            */

            int atLeastOneKeyFound = false;
            for (unsigned int i = 0; i < moveRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                const somi::dsi::tag_item* dsi_xtag = moveRequestList.get_tag(i);

                DB_GetNameAttr(dsi_xtag->name, &XTag);
                if (!dsi_xtag->len || !XTag || XTag->level != level)
                    continue;
                atLeastOneKeyFound = true;
            }
            if (!atLeastOneKeyFound)
            {
                char msg[256];
                snprintf(msg, sizeof(msg) - 1, "No Key found at query level (level %d)", level);
                msg[sizeof(msg) - 1] = 0;

                return makeOFCondition(OFM_dcmqrdb, EC_SOMI_NoKeyFound, OF_error, msg);
            }
        }

        /**** If current level beyond the QueryLevel
        ***/

        else  // if (level > queryLevel)
        {
            /** For this level, no key is allowed
            ** Parse the request list elements reffering to
            ** this level.
            ** Check that no key is provided
            */

            int atLeastOneKeyFound = false;
            for (unsigned int i = 0; i < moveRequestList.get_num_tags(); i++)
            {
                const DB_FindAttr* XTag = NULL;
                const somi::dsi::tag_item* dsi_xtag = moveRequestList.get_tag(i);

                DB_GetNameAttr(dsi_xtag->name, &XTag);
                if (!dsi_xtag->len || !XTag || XTag->level != level)
                    continue;
                atLeastOneKeyFound = true;
            }
            if (atLeastOneKeyFound)
            {
                char msg[256];
                snprintf(msg, sizeof(msg) - 1, "Key found beyond query level (level %d)", level);
                msg[sizeof(msg) - 1] = 0;

                return makeOFCondition(OFM_dcmqrdb, EC_SOMI_KeyFoundBeyondLevel, OF_error, msg);
            }
        }
    }
    return EC_Normal;
}

/************
**      Hierarchical Search Algorithm
**      Returns true if matching is ok, else returns false
*/

OFCondition SomiDcmDb::findHierarchicalCompare(const somi::dsi::node& findRequestList,
    const somi::dsi::node* record,
    DE_QUERY_LEVEL level,
    DE_QUERY_LEVEL infLevel,
    bool& match)
{
    DcmTagKey XTag;

    /**** If current level is above the QueryLevel
    ***/

    if (level < queryLevel_)
    {
        /** Get UID Tag for current level
         */
        DB_GetUIDTag(level, &XTag);

        /** Find Element with this XTag in Identifier list
         */
        const somi::dsi::tag_item* reqItem
            = findRequestList.findTag((static_cast<unsigned int>(XTag.getGroup()) << 16) | XTag.getElement());

        /** Element not found
         */

        if (reqItem == NULL)
        {
            match = false;

            char msg[256];
            snprintf(msg, sizeof(msg) - 1, "hierarchicalCompare : No UID Key found at level %d", static_cast<int>(level));
            msg[sizeof(msg) - 1] = 0;

            return makeOFCondition(OFM_dcmqrdb, EC_SOMI_NoKeyFound, OF_error, msg);
        }

        // allow widlcard matching for unique fields, required for qido-rs
        if (findRequestList.get_string(reqItem, "") != "*")
        {
            if (!record)
            {
                match = false;
                return EC_Normal;
            }

            /** Find element with the same XTag in index record
             */
            const somi::dsi::tag_item* recItem = record->findTag(reqItem->name);

            /** Compare with Single value matching
             ** If Match fails, return false
             */

            // better to keep it commented
            //            _somiVLOG_DEBUG("Matching field %x:%x", XTag.getGroup(), XTag.getElement());

            if (!dbmatch(findRequestList, reqItem, record, recItem))
            {
                match = false;
                return EC_Normal;
            }
        }

        /** Match succeeded.
         ** Try at next level
         */

        return findHierarchicalCompare(findRequestList, record, static_cast<DE_QUERY_LEVEL>(level + 1), infLevel, match);
    }

    /**** If current level is the QueryLevel
    ***/

    else if (level == queryLevel_)
    {
        /*** For each element in Identifier list
         **/
        for (unsigned int index = 0; index < findRequestList.get_num_tags(); index++)
        {
            /** Get the Tag level of this element
             */
            const somi::dsi::tag_item* reqItem = findRequestList.get_tag(index);
            if (!reqItem)
            {
                match = false;
                return EC_Normal;
            }

            // последовательность ?
            if (hasContainer(reqItem))
            {
                // да, проверяем
                if (!isArray(reqItem))
                {
                    // SQ должна быть Array
                    match = false;
                    return EC_Normal;
                }

                const somi::dsi::node* item = itemToNode(reqItem);
                unsigned int numItems = item->get_num_tags();
                const somi::dsi::tag_item* recItem = record ? record->findTag(reqItem->name) : NULL;

                if (recItem && !isArray(recItem))
                {
                    match = false;
                    return EC_Normal;
                }

                const somi::dsi::node* recItemS = itemToNode(recItem);

                for (unsigned int idx = 0; idx < numItems; idx++)
                {
                    const somi::dsi::node* seqItemReq = item->findSubTag(idx);
                    if (!seqItemReq)
                    {
                        match = false;
                        return EC_Normal;
                    }
                    const somi::dsi::node* seqItemRec = recItemS ? recItemS->findSubTag(idx) : NULL;

                    bool b = true;

                    OFCondition cond2 = findHierarchicalCompare(*seqItemReq, seqItemRec, level, infLevel, b);

                    if (cond2.bad())
                        return cond2;

                    if (!b)
                    {
                        match = false;
                        return EC_Normal;
                    }
                }
            }
            else
            {
#if 0
                DB_GetTagLevel(DcmTagKey
                               ((reqItem->name >> 16) & 0xFFFF, reqItem->name & 0xFFFF), &XTagLevel);

                /** If we are in the Study Root Information Model exception
                ** we must accept patients keys at the study level
                */

                if ((XTagLevel == PATIENT_LEVEL)
                        && (queryLevel_ == STUDY_LEVEL) && (infLevel == STUDY_LEVEL || infLevel == PATIENT_LEVEL));

                /** In other cases, only keys at the current level are
                ** taken into account. So skip this element.
                */

                else if (XTagLevel != level)
                    continue;

                /** Find element with the same XTag in index record
                */
#else
                const DB_FindAttr* attr = NULL;

                if (DB_GetNameAttr(reqItem->name, &attr).good() && attr->keyClass == UID_CLASS && attr->level < level)
                    // do not rematch UIDs from previous levels
                    continue;
#endif

                if (reqItem->len > 0)
                {
                    if (!record)
                    {
                        match = false;
                        return EC_Normal;
                    }

                    const somi::dsi::tag_item* recItem = record->findTag(reqItem->name);

                    /** Compare with appropriate Matching.
                    ** If Match fails, return false
                    */

                    // better to keep it commented
                    //                   _somiVLOG_DEBUG("Matching field %08x", reqItem->name);

                    if (!dbmatch(findRequestList, reqItem, record, recItem))
                    {
                        match = false;
                        return EC_Normal;
                    }
                }
            }
        }

        /*** If we are here, all matches succeeded at the current level.
         *** Perhaps check that we have tried at least one match ??
         **/

        match = true;
        return EC_Normal;
    }
    return EC_QRLocalDatabaseError;
}

OFCondition SomiDcmDb::moveHierarchicalCompare(const somi::dsi::node& findRequestList,
    const somi::dsi::node& record,
    DE_QUERY_LEVEL level,
    DE_QUERY_LEVEL infLevel,
    bool& match)
{
    DcmTagKey XTag;
    DE_QUERY_LEVEL XTagLevel = STUDY_LEVEL;

    /**** If current level is above the QueryLevel
    ***/

    if (level < queryLevel_)
    {
        /** Get UID Tag for current level
         */
        DB_GetUIDTag(level, &XTag);

        /** Find Element with this XTag in Identifier list
         */
        const somi::dsi::tag_item* reqItem
            = findRequestList.findTag((static_cast<unsigned int>(XTag.getGroup()) << 16) | XTag.getElement());

        /** Element not found
         */

        if (reqItem == NULL)
        {
            match = false;
            char msg[256];
            snprintf(msg, sizeof(msg) - 1, "hierarchicalMoveCompare : No UID Key found at level %d", static_cast<int>(level));
            msg[sizeof(msg) - 1] = 0;

            return makeOFCondition(OFM_dcmqrdb, EC_SOMI_NoKeyFound, OF_error, msg);
        }

        /** Find element with the same XTag in index record
         */
        const somi::dsi::tag_item* recItem = record.findTag(reqItem->name);

        /** Compare with Single value matching
         ** If Match fails, return false
         */

        //            _somiVLOG_DEBUG("Matching field %x:%x", XTag.getGroup(), XTag.getElement());

        // allow widlcard matching for unique fields, required for qido-rs
        if (findRequestList.get_string(reqItem, "") != "*" && !dbmatch(findRequestList, reqItem, &record, recItem))
        {
            match = false;
            return EC_Normal;
        }

        /** Match succeeded.
         ** Try at next level
         */

        return moveHierarchicalCompare(findRequestList, record, static_cast<DE_QUERY_LEVEL>(level + 1), infLevel, match);
    }

    /**** If current level is the QueryLevel
    ***/

    else if (level == queryLevel_)
    {
        /*** For each element in Identifier list
         **/
        for (unsigned int index = 0; index < findRequestList.get_num_tags(); index++)
        {
            /** Get the Tag level of this element
             */
            const somi::dsi::tag_item* reqItem = findRequestList.get_tag(index);

            DB_GetTagLevel(
                DcmTagKey(static_cast<uint16_t>((reqItem->name >> 16) & 0xFFFF), static_cast<uint16_t>(reqItem->name & 0xFFFF)),
                &XTagLevel);

#if 0
            /** If we are in the Study Root Information Model exception
                ** we must accept patients keys at the study level
                */

            if ((XTagLevel == PATIENT_LEVEL)
                    && (queryLevel_ == STUDY_LEVEL) && (infLevel == STUDY_LEVEL || infLevel == PATIENT_LEVEL));

            /** In other cases, only keys at the current level are
                ** taken into account. So skip this element.
                */

            else if (XTagLevel != level)
                continue;

            /** Find element with the same XTag in index record
                 */
#endif
            const somi::dsi::tag_item* recItem = record.findTag(reqItem->name);

            /** Compare with appropriate Matching.
             ** If Match fails, return false
             */

            //                _somiVLOG_DEBUG("Matching field %x:%x", XTag.getGroup(), XTag.getElement());

            if (!dbmatch(findRequestList, reqItem, &record, recItem))
            {
                match = false;
                return EC_Normal;
            }
        }

        /*** If we are here, all matches succeeded at the current level.
         *** Perhaps check that we have tried at least one match ??
         **/

        match = true;
        return EC_Normal;
    }
    return EC_QRLocalDatabaseError;
}

OFCondition SomiDcmDb::startFindRequest(const char* SOPClassUID,
    DcmDataset& findRequestIdentifiers,
    DcmQueryRetrieveDatabaseStatus* status,
    unsigned int nMaxRecordsInResult)
{
    OFCondition cond;
    DE_QUERY_LEVEL qLevel = PATIENT_LEVEL;  // highest legal level for a query in the current model
    DE_QUERY_LEVEL lLevel = IMAGE_LEVEL;    // lowest legal level for a query in the current model
    bool qrLevelFound = false;

    reset();

    if (strcmp(SOPClassUID, UID_FINDPatientRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_ROOT;
    else if (strcmp(SOPClassUID, UID_FINDStudyRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = STUDY_ROOT;
#ifndef NO_PATIENTSTUDYONLY_SUPPORT
    else if (strcmp(SOPClassUID, UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_STUDY;
#endif
    else
    {
        status->setStatus(STATUS_FIND_Refused_SOPClassNotSupported);
        return EC_QRLocalDatabaseError;
    }

    deDicomQuery queryParameters;
    chainLog(&queryParameters);

    queryParameters.open(findRequestIdentifiers, "(7D73,1030)", "desc");
    bool hasSOMIFields = queryParameters.cleanup(findRequestIdentifiers);

    /**** Parse Identifiers in the Dicom Object
    **** Find Query Level and contruct a list
    **** of query identifiers
    ***/

    somi::dsi::node findRequestList;
    findRequestList.create();

    /*
        // debugging code
        {
            std::ostringstream logstr;
            findRequestIdentifiers.print(logstr);
            _somiVLOG_INFO("Find SCP Request Identifiers:\n%s", logstr.str().c_str());
        }
    */
    unsigned long elemCount = findRequestIdentifiers.card();
    for (unsigned long elemIndex = 0; elemIndex < elemCount; elemIndex++)
    {
        DcmElement* dcelem = findRequestIdentifiers.getElement(elemIndex);

        DcmTagKey XTag = dcelem->getTag().getXTag();
#if CFIND_RESTRICTED_FIELDS_LIST
        if (XTag == DCM_QueryRetrieveLevel || DB_TagSupported(XTag))
#else
        if (1)
#endif
        {
            /** If element is the Query Level, store it in handle
             */
            if (XTag == DCM_QueryRetrieveLevel)
            {
                char* pc = NULL;
                char level[50];

                cond = dcelem->getString(pc);
                if (cond.good())
                {
                    size_t level_len = (dcelem->getLength() < 50) ? dcelem->getLength() : 49;
                    strncpy(level, pc, level_len);
                    level[level_len] = 0;
                    /*** Skip this two lines if you want strict comparison
                     **/
                    for (pc = level; *pc; pc++)
                        *pc = ((*pc >= 'a') && (*pc <= 'z')) ? 'A' - 'a' + *pc : *pc;

                    if (strncmp(level, PATIENT_LEVEL_STRING, strlen(PATIENT_LEVEL_STRING)) == 0)
                        queryLevel_ = PATIENT_LEVEL;
                    else if (strncmp(level, STUDY_LEVEL_STRING, strlen(STUDY_LEVEL_STRING)) == 0)
                        queryLevel_ = STUDY_LEVEL;
                    else if (strncmp(level, SERIE_LEVEL_STRING, strlen(SERIE_LEVEL_STRING)) == 0)
                        queryLevel_ = SERIE_LEVEL;
                    else if (strncmp(level, IMAGE_LEVEL_STRING, strlen(IMAGE_LEVEL_STRING)) == 0)
                        queryLevel_ = IMAGE_LEVEL;
                    else
                    {
                        _somiVLOG_DEBUG("startFindRequest() : Illegal query level (%s)", level);
                        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
                        return EC_QRLocalDatabaseError;
                    }
                }
                else
                {
                    _somiVLOG_DEBUG("startFindRequest() : Failed to get query level (%s)", cond.text());
                    status->setStatus(STATUS_FIND_Failed_UnableToProcess);
                    return EC_QRLocalDatabaseError;
                }
                qrLevelFound = true;
            }
            else
            {
                /** Else it is a query identifier.
                ** Append it to our RequestList if it is supported
                */
                findRequestList.addDcmElement(*dcelem);
            }
        }
    }

    /*
        // debugging code
        _somiVLOG_INFO("findRequestList: %s", findRequestList.toString(0).c_str());
    */

    if (!qrLevelFound)
    {
        /* The Query/Retrieve Level is missing */
        status->setStatus(STATUS_FIND_Failed_IdentifierDoesNotMatchSOPClass);
        _somiLOG_ERR("DB_startFindRequest(): missing Query/Retrieve Level");
        ;
        return EC_QRLocalDatabaseError;
    }

    switch (rootLevel_)
    {
        case PATIENT_ROOT:
            qLevel = PATIENT_LEVEL;
            lLevel = IMAGE_LEVEL;
            break;
        case STUDY_ROOT:
            qLevel = STUDY_LEVEL;
            lLevel = IMAGE_LEVEL;
            break;
        case PATIENT_STUDY:
            qLevel = PATIENT_LEVEL;
            lLevel = STUDY_LEVEL;
            break;
    }

    /**** Test the consistency of the request list
    ***/

    if (m_doCheckFindIdentifier)
    {
        cond = testFindRequestList(findRequestList, queryLevel_, qLevel, lLevel);
        if (cond != EC_Normal)
        {
            _somiLOG_WARN("DB_startFindRequest () : STATUS_FIND_Failed_IdentifierDoesNotMatchSOPClass - Invalid RequestList");
            status->setStatus(STATUS_FIND_Failed_IdentifierDoesNotMatchSOPClass);
            status->putErrorComments(cond.text());
            return (cond);
        }
    }
    // do find...
    std::list<std::pair<std::string, std::string>> dbFindResult;

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        _somiLOG_ERR("failed to open dicom storage");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to open dicom storage");
        return EC_QRLocalDatabaseError;
    }

    bool findResultSorted = false;
    bool findResultMatched = false;

    std::string tmp_str;

    unsigned int queryLimit = 0;

    switch (queryLevel_)
    {
        case PATIENT_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case STUDY_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case SERIE_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case IMAGE_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case WORKLIST_LEVEL:
            break;
    }

    if (queryParameters.limit_of() > 0)
    {
        queryLimit = queryParameters.limit_of();
    }

    bool modalitiesWanted = false;

    if (queryLevel_ <= STUDY_LEVEL)
    {
        const somi::dsi::tag_item* reqMod = findRequestList.findTag(0x00080060);
        const somi::dsi::tag_item* reqMods = findRequestList.findTag(0x00080061);

        modalitiesWanted = reqMods != NULL;

        if (reqMod)
        {
            std::string strReqMod;

            findRequestList.getString(reqMod, strReqMod);
            if (!reqMods || reqMods->len == 0)
                findRequestList.add(0x00080061, strReqMod);
            findRequestList.add(0x00080060, "");

            modalitiesWanted = true;
        }
    }

    if (!storage->cfind(
            queryParameters, rootLevel_, queryLevel_, findRequestList, dbFindResult, findResultSorted, findResultMatched))
    {
        _somiLOG_ERR("failed to search in storage db");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to search in storage db");
        return EC_QRLocalDatabaseError;
    }

    _somiVLOG_DEBUG("Preliminary C-FIND result contains %zu records, sorted=%s, matched=%s",
        dbFindResult.size(),
        findResultSorted ? "YES" : "NO",
        findResultMatched ? "YES" : "NO");

    std::string studyUID, imageUID;

    if (findResultSorted)
    {
        // speed optimized branch of the c-find for preliminary sorted (using database engine) results
        unsigned int offset = queryParameters.offset_of();

        std::map<std::string, int> dupStudies;
        unsigned int limit = queryLimit;

        _somiVLOG_DEBUG("use pre-sort optimization + offset: %u, limit: %u", offset, limit);

        unsigned int real_num_matched = 0;
        size_t num_matched = dbFindResult.size();
        for (const auto& w : dbFindResult)
        {
            studyUID = w.first;
            imageUID = w.second;
            if (findResultMatched && offset > 0)
            {
                offset--;
            }
            else
            {
                SomiStorageStudy* study = storage->getStudy(studyUID, false);
                if (study)
                {
                    SomiStorageItemLocker lock(study, false, false, true);
                    std::unique_ptr<SomiStorageImage> imu;

                    if (queryLevel_ > STUDY_LEVEL)
                    {
                        imu = study->allocImage(true, imageUID, false);
                    }
                    else
                    {
                        imu = study->allocImage(true, "", false);
                    }

                    somi::dsi::node* object;

                    if (imu && (object = imu->getDSI()))
                    {
                        // emulate ModalitiesInStudy field to process it later in compare proc
                        //                    object->add(0x00080061, object->findString(0x00080060));

                        if (modalitiesWanted)
                        {
                            std::set<std::string> modalities;

                            study->getListOfModalities(modalities);

                            std::string mod_vm;

                            for (const auto& modName : modalities)
                            {
                                if (mod_vm.length())
                                    mod_vm += "\\";
                                mod_vm += modName;
                            }
                            if (mod_vm.length())
                                object->add(0x00080061, mod_vm);
                        }

                        if (hasSOMIFields)
                        {
                            object->add(DCM_SomiStudyHoldStatus, static_cast<int>(study->isOnHold()), EVR_US);
                            object->add(DCM_SomiStudyRouteStatus, static_cast<int>(study->getRouteStatus()), EVR_US);
                            object->add(DCM_SomiStudyCompleteStatus, study->getCompleteStatus(), EVR_US);
                            object->add(DCM_SomiStudyCommitStatus, static_cast<int>(study->getCommitStatus()), EVR_US);
                            if (study->getOFDateTimeCreated().getISOFormattedDateTime(tmp_str, true, false, true, false))
                            {
                                object->add(DCM_SomiStudyArrived, tmp_str, 1, EVR_DT);
                            }

                            if (study->getOFDateTimeModified().getISOFormattedDateTime(tmp_str, true, false, true, false))
                            {
                                object->add(DCM_SomiStudyModified, tmp_str, 1, EVR_DT);
                            }

                            somi::net::Address local_addr;
                            if (study->getLocalAE(local_addr))
                            {
                                object->add(DCM_SomiDataReceivingAE, local_addr.path().toString(), 1, EVR_AE);
                                object->add(DCM_SomiDataReceivingHost, local_addr.host().toString(), 1, EVR_ST);
                                object->add(DCM_SomiDataReceivingPort, local_addr.port().tcp_port(), EVR_US);
                            }

                            somi::net::Address src_addr;
                            if (study->getSourceAE(src_addr, 0))
                            {
                                object->add(DCM_SomiDataSourceAE, src_addr.path().toString(), 1, EVR_AE);
                                object->add(DCM_SomiDataSendingAE, src_addr.path().toString(), 1, EVR_AE);
                                object->add(DCM_SomiDataSendingHost, src_addr.host().toString(), 1, EVR_ST);
                            }
                        }

                        if (queryLevel_ <= STUDY_LEVEL)
                        {
                            // NumberOfStudyRelatedInstances
                            object->add(0x00201208, static_cast<int>(study->getNumImages()));
                            if (findRequestList.findTag(DCM_SomiStudySize))
                            {
                                object->add64(DCM_SomiStudySize, study->getSize());
                            }
                            if (findRequestList.findTag(DCM_SomiStudyLastRouted))
                            {
                                OFDateTime last_routed = study->getOFDateTimeLastRouted();

                                if (last_routed.isValid()
                                    && last_routed.getISOFormattedDateTime(tmp_str, true, false, true, false))
                                {
                                    object->add(DCM_SomiStudyLastRouted, tmp_str, 1, EVR_DT);
                                }
                                else
                                {
                                    object->add(DCM_SomiStudyLastRouted, "", 1, EVR_DT);
                                }
                            }
                        }

                        bool MatchFound = false;
                        if (!findResultMatched)
                        {
                            cond = findHierarchicalCompare(findRequestList, object, qLevel, qLevel, MatchFound);
                            if (cond != EC_Normal)
                            {
                                if (status)
                                {
                                    status->setStatus(STATUS_FIND_Failed_IdentifierDoesNotMatchSOPClass);
                                    status->putErrorComments(cond.text());
                                }
                                return cond;
                            }
                        }
                        else
                        {
                            MatchFound = true;
                        }

                        if (MatchFound)
                        {
                            if (!findResultMatched && offset > 0)
                            {
                                offset--;
                            }
                            else
                            {
                                if (dupStudies.find(studyUID) == dupStudies.end())
                                {
                                    if (queryLimit > 0 && dupStudies.size() >= queryLimit)
                                        break;

                                    dupStudies[studyUID] = 1;
                                }

                                // размещаем это после окончания всех проверок
                                if (queryLevel_ == SERIE_LEVEL)
                                {
                                    if (findRequestList.findTag(DCM_NumberOfSeriesRelatedInstances))
                                    {
                                        std::string seriesUID = object->findString(0x0020000e);
                                        if (seriesUID.length())
                                        {
                                            // NumberOfSeriesRelatedInstances
                                            object->add(
                                                0x00201209, static_cast<int>(study->getNumberOfSeriesInstances(seriesUID)));
                                        }
                                    }
                                }

                                std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();
                                r->create(256, 0, 512);

                                r->copy(*object, &findRequestList, true, true);

                                std::string charSet;

                                if (object->find(0x00080005, charSet) && charSet.length())
                                {
                                    r->add(0x00080005, charSet);
                                }

                                m_result_records.emplace_back(std::move(r));
                                real_num_matched++;
                                if (limit)
                                {
                                    if (limit == 1)
                                    {
                                        break;
                                    }
                                    else
                                        limit--;
                                }
                            }
                        }
                    }
                    else
                    {
                        _somiVLOG_ERR("Failed to get dsi for study %s", studyUID.c_str());
                    }
                }
                else
                {
                    _somiVLOG_ERR("Failed to lock study %s", studyUID.c_str());
                }
            }
        }

        if (queryLimit > 0 && real_num_matched < queryLimit)
        {
            num_matched = real_num_matched;
        }

        if (hasSOMIFields)
        {
            for (size_t i = 0; i < m_result_records.size(); i++)
            {
                m_result_records[i]->add(DCM_SomiFindNumMatched, static_cast<int>(num_matched), EVR_UL);
            }
        }
        m_result_pos = 0;
    }
    else
    {
        // slow ineffective access and sort is here
        for (const auto& w : dbFindResult)
        {
            studyUID = w.first;
            imageUID = w.second;

            SomiStorageStudy* study = storage->getStudy(studyUID, false);
            if (study)
            {
                SomiStorageItemLocker lock(study, false, false, true);
                std::unique_ptr<SomiStorageImage> imu;

                if (queryLevel_ > STUDY_LEVEL)
                {
                    imu = study->allocImage(true, imageUID, false);
                }
                else
                {
                    imu = study->allocImage(true, "", false);
                }

                somi::dsi::node* object;

                if (imu && (object = imu->getDSI()))
                {
                    // emulate ModalitiesInStudy field to process it later in compare proc
                    //                    object->add(0x00080061, object->findString(0x00080060));

                    if (modalitiesWanted)
                    {
                        std::set<std::string> modalities;

                        study->getListOfModalities(modalities);

                        std::string mod_vm;

                        for (const auto& modName : modalities)
                        {
                            if (mod_vm.length())
                                mod_vm += "\\";
                            mod_vm += modName;
                        }
                        if (mod_vm.length())
                            object->add(0x00080061, mod_vm);
                    }

                    if (hasSOMIFields)
                    {
                        object->add(DCM_SomiStudyHoldStatus, static_cast<int>(study->isOnHold()), EVR_US);
                        object->add(DCM_SomiStudyRouteStatus, static_cast<int>(study->getRouteStatus()), EVR_US);
                        object->add(DCM_SomiStudyCompleteStatus, study->getCompleteStatus(), EVR_US);
                        object->add(DCM_SomiStudyCommitStatus, static_cast<int>(study->getCommitStatus()), EVR_US);
                        if (study->getOFDateTimeCreated().getISOFormattedDateTime(tmp_str, true, false, true, false))
                        {
                            object->add(DCM_SomiStudyArrived, tmp_str, 1, EVR_DT);
                        }

                        if (study->getOFDateTimeModified().getISOFormattedDateTime(tmp_str, true, false, true, false))
                        {
                            object->add(DCM_SomiStudyModified, tmp_str, 1, EVR_DT);
                        }

                        somi::net::Address local_addr;
                        if (study->getLocalAE(local_addr))
                        {
                            object->add(DCM_SomiDataReceivingAE, local_addr.path().toString(), 1, EVR_AE);
                            object->add(DCM_SomiDataReceivingHost, local_addr.host().toString(), 1, EVR_ST);
                            object->add(DCM_SomiDataReceivingPort, local_addr.port().tcp_port(), EVR_US);
                        }

                        somi::net::Address src_addr;
                        if (study->getSourceAE(src_addr, 0))
                        {
                            object->add(DCM_SomiDataSourceAE, src_addr.path().toString(), 1, EVR_AE);
                            object->add(DCM_SomiDataSendingAE, src_addr.path().toString(), 1, EVR_AE);
                            object->add(DCM_SomiDataSendingHost, src_addr.host().toString(), 1, EVR_ST);
                        }
                    }

                    if (queryLevel_ <= STUDY_LEVEL)
                    {
                        // NumberOfStudyRelatedInstances
                        object->add(0x00201208, static_cast<int>(study->getNumImages()));
                        if (findRequestList.findTag(DCM_SomiStudySize))
                        {
                            object->add64(DCM_SomiStudySize, study->getSize());
                        }
                        if (findRequestList.findTag(DCM_SomiStudyLastRouted))
                        {
                            OFDateTime last_routed = study->getOFDateTimeLastRouted();

                            if (last_routed.isValid() && last_routed.getISOFormattedDateTime(tmp_str, true, false, true, false))
                            {
                                object->add(DCM_SomiStudyLastRouted, tmp_str, 1, EVR_DT);
                            }
                            else
                            {
                                object->add(DCM_SomiStudyLastRouted, "", 1, EVR_DT);
                            }
                        }
                    }

                    bool MatchFound = false;
                    cond = findHierarchicalCompare(findRequestList, object, qLevel, qLevel, MatchFound);
                    if (cond != EC_Normal)
                    {
                        if (status)
                        {
                            status->setStatus(STATUS_FIND_Failed_IdentifierDoesNotMatchSOPClass);
                            status->putErrorComments(cond.text());
                        }
                    }

                    if (MatchFound)
                    {
                        // размещаем это после окончания всех проверок
                        if (queryLevel_ == SERIE_LEVEL)
                        {
                            if (findRequestList.findTag(DCM_NumberOfSeriesRelatedInstances))
                            {
                                std::string seriesUID = object->findString(0x0020000e);
                                if (seriesUID.length())
                                {
                                    // NumberOfSeriesRelatedInstances
                                    object->add(0x00201209, static_cast<int>(study->getNumberOfSeriesInstances(seriesUID)));
                                }
                            }
                        }

                        std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();
                        r->create(256, 256, 512);

                        r->copy(*object, &findRequestList, true, true);

                        std::string charSet;

                        if (object->find(0x00080005, charSet) && charSet.length())
                        {
                            r->add(0x00080005, charSet);
                        }

                        r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));

                        if (hasSOMIFields)
                        {
                            // nextFindResponse method will update this field
                            r->add(DCM_SomiFindNumMatched, 0, EVR_UL);
                        }

                        m_result_records.emplace_back(std::move(r));
                    }
                }
            }
        }
        queryParameters.sort(m_result_records);
        m_result_pos = queryParameters.offset_of();
    }
    m_result_query_limit = m_result_limit = queryLimit ? queryLimit + 1 : 0;
    m_result_query_offset = m_result_pos;

    _somiVLOG_WARN("Fetch c-find records, offset %u, limit %u, %" SIZE_T_FMT "u records",
        m_result_pos,
        m_result_limit ? m_result_limit - 1 : 0,
        m_result_records.size());

    return EC_Normal;
}

OFCondition SomiDcmDb::nextFindResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status)
{
    OFCondition cond = EC_Normal;

    if (m_result_pos >= m_result_records.size() || m_result_limit == 1)
    {
        *findResponseIdentifiers = NULL;
        status->setStatus(STATUS_Success);

        return (EC_Normal);
    }

    somi::dsi::node* r = m_result_records[m_result_pos].get();

    *findResponseIdentifiers = new DcmDataset;
    if (*findResponseIdentifiers != NULL)
    {
        const char* queryLevelString = "";

        // std::string studyUID = r->findString(0x0020000d);
        unsigned int dfnm_tag
            = (static_cast<unsigned int>(DCM_SomiFindNumMatched.getGroup()) << 16) | DCM_SomiFindNumMatched.getElement();

        if (r->findi(dfnm_tag, -1) == 0)
        {
            size_t n = m_result_records.size() - m_result_query_offset;
            r->add(dfnm_tag, static_cast<int>(n), somi::dsi::DSI_EVR_UL);
        }


        /*** Put responses
         **/

        r->copyToDataset(*findResponseIdentifiers);

        /*** Append the Query level
         **/

        switch (getQueryLevel())
        {
            case PATIENT_LEVEL:
                queryLevelString = PATIENT_LEVEL_STRING;
                break;
            case STUDY_LEVEL:
                queryLevelString = STUDY_LEVEL_STRING;
                break;
            case SERIE_LEVEL:
                queryLevelString = SERIE_LEVEL_STRING;
                break;
            case IMAGE_LEVEL:
                queryLevelString = IMAGE_LEVEL_STRING;
                break;
            case WORKLIST_LEVEL:
                [[fallthrough]];
            default:
                // TODO: add WORKLIST_LEVEL and 'default' values
                break;
        }
        DU_putStringDOElement(*findResponseIdentifiers, DCM_QueryRetrieveLevel, queryLevelString);
#ifdef DEBUG
        if (debugLevelVerbosity())
        {
            COUT << "DB: findResponseIdentifiers:" << std::endl;
            (*findResponseIdentifiers)->print(COUT);
        }
#endif
    }

    if (m_result_limit)
        m_result_limit--;

    m_result_pos++;

    return EC_Normal;
}

OFCondition SomiDcmDb::cancelFindRequest(DcmQueryRetrieveDatabaseStatus* status)
{
    status->setStatus(STATUS_FIND_Cancel_MatchingTerminatedDueToCancelRequest);

    return (EC_Normal);
}

struct DB_WorklistAttr
{
    DcmTagKey tag;
    DB_WKEY_TYPE
    keyAttr;
    DB_KEY_CLASS
    keyClass;
    const DB_WorklistAttr* elements;
    unsigned int numOfElement;

    /* to passify some C++ compilers */
    DB_WorklistAttr(const DcmTagKey& t, DB_WKEY_TYPE kt, DB_KEY_CLASS kc)
    : tag(t)
    , keyAttr(kt)
    , keyClass(kc)
    , elements(nullptr)
    , numOfElement(0)
    {
    }

    DB_WorklistAttr(
        const DcmTagKey& t, DB_WKEY_TYPE kt, DB_KEY_CLASS kc, const DB_WorklistAttr* elements_, unsigned int numOfElement_)
    : tag(t)
    , keyAttr(kt)
    , keyClass(kc)
    , elements(elements_)
    , numOfElement(numOfElement_)
    {
    }
};

static const DB_WorklistAttr ProtocolCodeSequence[] = { DB_WorklistAttr(DCM_CodeValue, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_CodingSchemeVersion, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_CodingSchemeDesignator, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_CodeMeaning, MATCHING_KEY, STRING_CLASS) };

static const DB_WorklistAttr ScheduledProcedureStepSequence[]
    = { DB_WorklistAttr(DCM_ScheduledStationAETitle, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepStartDate, MATCHING_KEY, DATE_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepStartTime, MATCHING_KEY, TIME_CLASS),
          DB_WorklistAttr(DCM_Modality, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledPerformingPhysicianName, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepDescription, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledStationName, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepLocation, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_PreMedication, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepID, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_RequestedContrastAgent, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_CommentsOnTheScheduledProcedureStep, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepStatus, MATCHING_KEY, STRING_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepEndDate, MATCHING_KEY, DATE_CLASS),
          DB_WorklistAttr(DCM_ScheduledProcedureStepEndTime, MATCHING_KEY, TIME_CLASS),
          DB_WorklistAttr(DCM_ScheduledProtocolCodeSequence,
              MATCHING_KEY,
              STRING_CLASS,
              ProtocolCodeSequence,
              sizeof(ProtocolCodeSequence) / sizeof(ProtocolCodeSequence[0])) };

static const DB_WorklistAttr ReferencedStudySequence[] = { DB_WorklistAttr(DCM_ReferencedSOPClassUID, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReferencedSOPInstanceUID, RETURN_KEY, STRING_CLASS) };

static const DB_WorklistAttr TbWorklistAttr[] = { DB_WorklistAttr(DCM_Modality, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientBirthDate, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SpecificCharacterSet, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ScheduledProcedureStepSequence,
        MATCHING_KEY,
        STRING_CLASS,
        ScheduledProcedureStepSequence,
        sizeof(ScheduledProcedureStepSequence) / sizeof(ScheduledProcedureStepSequence[0])),
    DB_WorklistAttr(DCM_RequestedProcedureID, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestedProcedureDescription, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_StudyInstanceUID, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReferencedStudySequence,
        RETURN_KEY,
        STRING_CLASS,
        ReferencedStudySequence,
        sizeof(ReferencedStudySequence) / sizeof(ReferencedStudySequence[0])),
    DB_WorklistAttr(DCM_RequestedProcedurePriority, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientTransportArrangements, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_AccessionNumber, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestingPhysician, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReferringPhysicianName, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_InstitutionalDepartmentName, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_AdmissionID, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_CurrentPatientLocation, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReferencedPatientSequence,
        RETURN_KEY,
        STRING_CLASS,
        ReferencedStudySequence,
        sizeof(ReferencedStudySequence) / sizeof(ReferencedStudySequence[0])),
    DB_WorklistAttr(DCM_PatientName, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientID, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientBirthDate, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientSex, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientWeight, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ConfidentialityConstraintOnPatientDataDescription, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientState, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PregnancyStatus, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_MedicalAlerts, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_Allergies, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SpecialNeeds, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_NamesOfIntendedRecipientsOfResults, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_InstitutionName, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_AdmittingDiagnosesDescription, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RETIRED_OtherPatientIDs, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientSize, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_EthnicGroups, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientComments, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_AdditionalPatientHistory, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_LastMenstrualDate, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_InstitutionAddress, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_OtherPatientNames, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PatientAddress, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_MilitaryRank, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SmokingStatus, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestingService, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RETIRED_IssuerOfAdmissionID, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReasonForTheRequestedProcedure, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestedProcedureLocation, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ConfidentialityCode, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ReportingPriority, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestedProcedureComments, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RETIRED_ReasonForTheImagingServiceRequest, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_IssueDateOfImagingServiceRequest, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_IssueTimeOfImagingServiceRequest, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_OrderEnteredBy, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_OrderEntererLocation, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_OrderCallbackPhoneNumber, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_PlacerOrderNumberImagingServiceRequest, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_FillerOrderNumberImagingServiceRequest, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_ImagingServiceRequestComments, RETURN_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_RequestedProcedureCodeSequence,
        MATCHING_KEY,
        STRING_CLASS,
        ProtocolCodeSequence,
        sizeof(ProtocolCodeSequence) / sizeof(ProtocolCodeSequence[0])),

    // somi reserved fields allowed for matching
    DB_WorklistAttr(DCM_SomiWorklistReservedST1, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedST2, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedDA, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedTM, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedDT, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedUS, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedUL, MATCHING_KEY, STRING_CLASS),
    DB_WorklistAttr(DCM_SomiWorklistReservedUI, MATCHING_KEY, STRING_CLASS),

    // scheduled procedure step start date/time combined field for sorting and search
    DB_WorklistAttr(DCM_SomiWorkitemSPSStart, MATCHING_KEY, DATETIME_CLASS) };

static unsigned int NbWorklistAttr = ((sizeof(TbWorklistAttr)) / (sizeof(TbWorklistAttr[0])));

std::string SomiDcmDb::getAllowedMWLFields()
{
    auto level = [](unsigned int l)
    {
        return std::string(l * 2, ' ');
    };

    auto mwlf = [](const DB_WorklistAttr* f)
    {
        std::string s;
        DcmTag t(f->tag, (f->tag.getGroup() == 0x7D73) ? "NS SOMI" : NULL);

        s += t.toString();

        switch (f->keyAttr)
        {
            case RETURN_KEY:
                s += " [R]";
                break;
            case MATCHING_KEY:
                s += " [M]";
                break;
        }

        s += " ";
        s.append(t.getTagName());

        return s;
    };

    std::function<std::string(unsigned int, const DB_WorklistAttr*, unsigned int)> mwld
        = [&mwld, &mwlf, &level](unsigned int l, const DB_WorklistAttr* lst, unsigned int n)
    {
        std::string s;

        std::vector<unsigned int> attri;
        for (unsigned int i = 0; i < n; i++)
        {
            attri.push_back(i);
        }

        std::sort(attri.begin(),
            attri.end(),
            [lst](unsigned int a, unsigned int b) -> bool
            {
                return lst[a].tag < lst[b].tag ? true : false;
            });

        for (unsigned int i : attri)
        {
            s += level(l);
            if (lst[i].elements)
            {
                s += mwlf(&lst[i]);
                s += " {\n";
                s += mwld(l + 1, lst[i].elements, lst[i].numOfElement);
                s += level(l) + "}\n";
            }
            else
            {
                s += mwlf(&lst[i]) + "\n";
            }
        }
        return s;
    };

    return mwld(0, TbWorklistAttr, NbWorklistAttr);
}

static bool buildWorklistReqObjects(
    somi::dsi::node& req, DcmItem& searchMask, const DB_WorklistAttr* attrs, unsigned int numAttrs)
{
    // remember the number of data elements in the search mask
    unsigned long numOfElementsInSearchMask = searchMask.card();

    // start a loop; go through all data elements in the search mask, for each element, do some checking
    unsigned long i = 0;
    while (i < numOfElementsInSearchMask)
    {
        // determine current element
        DcmElement* element = searchMask.getElement(i);

        if (!element)
            return false;

        // Depending on if the current element is a sequence or not, process this element.
        if (element->ident() != EVR_SQ)
        {
            int keyType = -1;
            DcmTagKey elementKey = element->getTag().getXTag();
            for (unsigned int iAttr = 0; iAttr < numAttrs; iAttr++)
            {
                if (elementKey == attrs[iAttr].tag)
                {
                    keyType = attrs[iAttr].keyAttr;
                    break;
                }
            }
            switch (keyType)
            {
                case MATCHING_KEY:
                    req.addDcmElement(*element);
                    break;
                case RETURN_KEY:
                    if (elementKey != DCM_SpecificCharacterSet)
                    {
                        if (element->getLength() != 0)
                        {
                            somiVLOG_INFO(
                                "Worklist: Non-empty return key attribute (%x, %x) encountered in the search mask. The specified value will be overridden.",
                                elementKey.getGroup(),
                                elementKey.getElement());
                        }
                    }
                    break;
                default:
                    // skipping unknown attributes
                    break;
                    // return false;
            }
        }
        else
        {
            int keyType = -1;
            unsigned int iAttr = 0;
            DcmTagKey elementKey = element->getTag().getXTag();
            for (; iAttr < numAttrs; iAttr++)
            {
                if (elementKey == attrs[iAttr].tag)
                {
                    keyType = attrs[iAttr].keyAttr;
                    break;
                }
            }
            switch (keyType)
            {
                case MATCHING_KEY:
                {
                    // add subelement
                    unsigned int name = (static_cast<unsigned int>(elementKey.getGroup()) << 16) | elementKey.getElement();
                    somi::dsi::node* dsi = req.setArray(name, false);
                    if (dsi && dsi->create())
                    {
                        unsigned long numOfSubItems = (reinterpret_cast<DcmSequenceOfItems*>(element))->card();

                        unsigned long is = 0;
                        while (is < numOfSubItems)
                        {
                            // determine current element
                            DcmItem* item = (reinterpret_cast<DcmSequenceOfItems*>(element))->getItem(is);
                            if (item)
                            {
                                somi::dsi::node* subitem = dsi->insertMap(static_cast<unsigned int>(is), true);

                                if (!buildWorklistReqObjects(*subitem, *item, attrs[iAttr].elements, attrs[iAttr].numOfElement))
                                {
                                    return false;
                                }
                            }
                            is++;
                        }
                    }
                    else
                        return false;
                }
                break;
                case RETURN_KEY:
                    break;
                default:
                    if (elementKey.getGroup() != 0x7D73)
                    {
                        somiVLOG_INFO(
                            "Worklist: Unsupported (sequence) attribute (%x, %x) encountered in the search mask. This attribute will not be existent in any result dataset.",
                            elementKey.getGroup(),
                            elementKey.getElement());
                    }
            }
        }
        i++;
    }
    return true;
}

OFCondition worklistCompare(const somi::dsi::node& findRequestList, const somi::dsi::node* record, bool& match)
{
    /*** For each element in Identifier list
     **/
    for (unsigned int index = 0; index < findRequestList.get_num_tags(); index++)
    {
        /** Get the Tag level of this element
         */
        const somi::dsi::tag_item* reqItem = findRequestList.get_tag(index);
        if (reqItem == nullptr)
            continue;

        // последовательность ?
        if (hasContainer(reqItem))
        {
            // да, проверяем
            if (!isArray(reqItem))
            {
                // SQ должна быть Array
                match = false;
                return EC_Normal;
            }

            const somi::dsi::node* item = itemToNode(reqItem);
            unsigned int numItems = item->get_num_tags();
            const somi::dsi::tag_item* recItem = record ? record->findTag(reqItem->name) : NULL;

            if (recItem && !isArray(recItem))
            {
                match = false;
                return EC_Normal;
            }

            const somi::dsi::node* recItemS = itemToNode(recItem);

            for (unsigned int idx = 0; idx < numItems; idx++)
            {
                const somi::dsi::node* seqItemReq = item->findSubTag(idx);
                if (!seqItemReq)
                {
                    match = false;
                    return EC_Normal;
                }

                const somi::dsi::node* seqItemRec = recItemS ? recItemS->findSubTag(idx) : NULL;

                bool b = true;

                worklistCompare(*seqItemReq, seqItemRec, b);

                if (!b)
                {
                    match = false;
                    return EC_Normal;
                }
            }
        }
        else
        {
            /** Find element with the same XTag in index record
             */

            const somi::dsi::tag_item* recItem = record ? record->findTag(reqItem->name) : NULL;

            /** Compare with appropriate Matching.
             ** If Match fails, return false
             */

            if (!dbmatch(findRequestList, reqItem, record, recItem))
            {
                match = false;
                return EC_Normal;
            }
        }
    }

    /*** If we are here, all matches succeeded at the current level.
     *** Perhaps check that we have tried at least one match ??
     **/

    match = true;
    return EC_Normal;
}

OFCondition SomiDcmDb::startWorklistRequest([[maybe_unused]] const char* SOPClassUID,
    DcmDataset& findRequestIdentifiers,
    DcmQueryRetrieveDatabaseStatus* status,
    unsigned int nMaxRecordsInResult)
{
    bool addSOPInstanceUID = false;

    reset();

    deDicomQuery queryParameters;
    chainLog(&queryParameters);

    queryParameters.open(findRequestIdentifiers, "(7D73,10A8)", "desc");
    bool hasSOMIFields = queryParameters.cleanup(findRequestIdentifiers);

    // Modality workaround, check if root modality fields is present and push it to (0040, 0100) sequence if required
    {
        std::string modality;

        if (findRequestIdentifiers.findAndGetOFStringArray(DCM_ModalitiesInStudy, modality).good())
        {
            if (modality.length())
            {
                findRequestIdentifiers.putAndInsertOFStringArray(DCM_Modality, modality);
            }
            // remove 0061 we don't need it anymore
            DcmElement* minss = findRequestIdentifiers.remove(DCM_ModalitiesInStudy);
            if (minss)
                delete minss;
        }

        if (findRequestIdentifiers.findAndGetOFStringArray(DCM_Modality, modality).good() && modality.length())
        {
            DcmItem* item = NULL;

            if (findRequestIdentifiers.findOrCreateSequenceItem(DCM_ScheduledProcedureStepSequence, item).good())
            {
                std::string spssModality;

                if (item->findAndGetOFString(DCM_Modality, spssModality).bad() || spssModality.length() == 0)
                {
                    item->putAndInsertOFStringArray(DCM_Modality, modality);
                }
            }
        }

        if (findRequestIdentifiers.tagExists(DCM_SOPInstanceUID))
        {
            addSOPInstanceUID = true;
        }
    }

    somi::dsi::node findRequestList;
    findRequestList.create();

    bool res = buildWorklistReqObjects(findRequestList, findRequestIdentifiers, TbWorklistAttr, NbWorklistAttr);

    if (res)
    {
#ifndef _DSI_TEST_ENVIRONMENT_
        _somiLOG_INFO("Dumping Worklist request:");
        findRequestList.dump(
            [this](const auto& msg)
            {
                _somiLOG_INFO(msg);
            });
#endif
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);

    if (!storage)
    {
        _somiLOG_ERR("failed to open dicom storage");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to open dicom storage");
        return EC_QRLocalDatabaseError;
    }

    unsigned int queryLimit = nMaxRecordsInResult;

    if (queryParameters.limit_of() > 0)
    {
        queryLimit = queryParameters.limit_of();
    }

    bool findResultSorted = false;
    bool findResultMatched = false;

    std::list<std::pair<std::string, std::string>> dbFindResult;

    if (!storage->cfind_worklist(queryParameters, findRequestList, dbFindResult, findResultSorted, findResultMatched))
    {
        _somiLOG_ERR("failed to search in storage db");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to search in storage db");
        return EC_QRLocalDatabaseError;
    }

    _somiVLOG_DEBUG("Preliminary Worklist C-FIND result contains %u records, sorted=%s, matched=%s",
        static_cast<unsigned int>(dbFindResult.size()),
        findResultSorted ? "YES" : "NO",
        findResultMatched ? "YES" : "NO");

    if (findResultSorted)
    {
        // speed optimized branch of the c-find for preliminary sorted (using database engine) results
        unsigned int offset = queryParameters.offset_of();
        unsigned int limit = queryLimit;

        _somiVLOG_DEBUG("use pre-sort optimization + offset: %u, limit: %u", offset, limit);

        unsigned int real_num_matched = 0;
        unsigned int num_matched = static_cast<unsigned int>(dbFindResult.size());

        for (const auto& w : dbFindResult)
        {
            if (findResultMatched && offset > 0)
            {
                offset--;
            }
            else
            {
                somi::dsi::node worklistObj;
                if (!worklistObj.read(w.second, true).good())
                {
                    _somiVLOG_WARN("Could not read worklist file %s properly. File will be ignored.", w.second.c_str());
                }
                else
                {
                    bool MatchFound = false;

                    if (hasSOMIFields)
                    {
                        const somi::dsi::node *sched_seq = worklistObj.findSubTag(0x00400100), *sched_seq_item = NULL;
                        if (sched_seq)
                        {
                            sched_seq_item = sched_seq->findSubTag(0);
                        }

                        if (sched_seq_item)
                        {
                            std::string sps_start_date_str, sps_start_time_str;
                            OFDate sps_start_date;
                            OFTime sps_start_time;

                            if (sched_seq_item->find(0x00400002, sps_start_date_str)
                                && sched_seq_item->find(0x00400003, sps_start_time_str))
                            {
                                if (DcmDate::getOFDateFromString(sps_start_date_str, sps_start_date).good()
                                    && DcmTime::getOFTimeFromString(sps_start_time_str, sps_start_time).good())
                                {
                                    std::string tmp_str;
                                    if (OFDateTime(sps_start_date, sps_start_time)
                                            .getISOFormattedDateTime(tmp_str, true, false, true, false))
                                    {
                                        worklistObj.add(DCM_SomiWorkitemSPSStart, tmp_str, 1, EVR_DT);
                                    }
                                }
                            }
                        }
                    }

                    OFCondition cond = EC_Normal;

                    if (!findResultMatched)
                    {
                        cond = worklistCompare(findRequestList, &worklistObj, MatchFound);
                    }
                    else
                        MatchFound = true;

                    if (cond.good() && MatchFound)
                    {
                        if (!findResultMatched && offset > 0)
                        {
                            offset--;
                        }
                        else
                        {
                            std::unique_ptr<somi::dsi::node> result = std::make_unique<somi::dsi::node>();

                            result->create();
                            result->copy(worklistObj, NULL, true);

                            std::string rm = result->findString(0x00080060);

                            if (rm.length() == 0)
                            {
                                const somi::dsi::node* spss = result->findSubTag(0x00400100);
                                if (spss)
                                {
                                    const somi::dsi::node* spsi = result->findSubTag(0);
                                    if (spsi)
                                    {
                                        std::string rms = spsi->findString(0x00080060);
                                        if (rms.length())
                                        {
                                            result->add(0x00080060, rms);
                                        }
                                    }
                                }
                            }
                            result->remove(DCM_TransactionUID);
                            if (!addSOPInstanceUID)
                            {
                                result->remove(DCM_SOPInstanceUID);
                                result->remove(DCM_SOPClassUID);
                            }
                            else
                            {
                                result->add(DCM_SOPInstanceUID, w.first, 1, EVR_UI);
                            }
                            m_result_records.emplace_back(std::move(result));
                            real_num_matched++;
                            if (limit)
                            {
                                if (limit == 1)
                                {
                                    break;
                                }
                                else
                                    limit--;
                            }
                        }
                    }
                }
            }
        }
        if (queryLimit > 0 && real_num_matched < queryLimit)
        {
            num_matched = real_num_matched;
        }

        if (hasSOMIFields)
        {
            for (size_t i = 0; i < m_result_records.size(); i++)
            {
                m_result_records[i]->add(DCM_SomiFindNumMatched, static_cast<int>(num_matched), EVR_UL);
            }
        }
        m_result_pos = 0;
    }
    else
    {
        // slow ineffective access and sort is here
        for (const auto& w : dbFindResult)
        {
            somi::dsi::node worklistObj;
            if (!worklistObj.read(w.second, true).good())
            {
                _somiVLOG_WARN("Could not read worklist file %s properly. File will be ignored.", w.second.c_str());
            }
            else
            {
                bool MatchFound = false;

                if (hasSOMIFields)
                {
                    // nextWorklistResponse method will update this field
                    worklistObj.add(DCM_SomiFindNumMatched, 0, EVR_UL);

                    const somi::dsi::node *sched_seq = worklistObj.findSubTag(0x00400100), *sched_seq_item = NULL;
                    if (sched_seq)
                    {
                        sched_seq_item = sched_seq->findSubTag(0);
                    }

                    if (sched_seq_item)
                    {
                        std::string sps_start_date_str, sps_start_time_str;
                        OFDate sps_start_date;
                        OFTime sps_start_time;

                        if (sched_seq_item->find(0x00400002, sps_start_date_str)
                            && sched_seq_item->find(0x00400003, sps_start_time_str))
                        {
                            if (DcmDate::getOFDateFromString(sps_start_date_str, sps_start_date).good()
                                && DcmTime::getOFTimeFromString(sps_start_time_str, sps_start_time).good())
                            {
                                std::string tmp_str;
                                if (OFDateTime(sps_start_date, sps_start_time)
                                        .getISOFormattedDateTime(tmp_str, true, false, true, false))
                                {
                                    worklistObj.add(DCM_SomiWorkitemSPSStart, tmp_str, 1, EVR_DT);
                                }
                            }
                        }
                    }
                }

                OFCondition cond = worklistCompare(findRequestList, &worklistObj, MatchFound);

                if (cond.good() && MatchFound)
                {
                    std::unique_ptr<somi::dsi::node> result = std::make_unique<somi::dsi::node>();

                    result->create();
                    result->copy(worklistObj, NULL, true);

                    std::string rm = result->findString(0x00080060);

                    if (rm.length() == 0)
                    {
                        const somi::dsi::node* spss = result->findSubTag(0x00400100);
                        if (spss)
                        {
                            const somi::dsi::node* spsi = result->findSubTag(0);
                            if (spsi)
                            {
                                std::string rms = spsi->findString(0x00080060);
                                if (rms.length())
                                {
                                    result->add(0x00080060, rms);
                                }
                            }
                        }
                    }
                    result->remove(DCM_TransactionUID);
                    if (!addSOPInstanceUID)
                    {
                        result->remove(DCM_SOPInstanceUID);
                        result->remove(DCM_SOPClassUID);
                    }
                    else
                    {
                        result->add(DCM_SOPInstanceUID, w.first, 1, EVR_UI);
                    }
                    m_result_records.emplace_back(std::move(result));
                }
            }
        }
        queryParameters.sort(m_result_records);
        m_result_pos = queryParameters.offset_of();
    }

    m_result_query_limit = m_result_limit = queryLimit ? queryLimit + 1 : 0;
    m_result_query_offset = m_result_pos;

    _somiVLOG_WARN("Fetch Worklist c-find records, offset %u, limit %u, %" SIZE_T_FMT "u records",
        m_result_pos,
        m_result_limit ? m_result_limit - 1 : 0,
        m_result_records.size());

    // m_targetCS;

    return (EC_Normal);
}

OFCondition SomiDcmDb::nextWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status)
{
    OFCondition cond = EC_Normal;

    if (m_result_pos >= m_result_records.size() || m_result_limit == 1)
    {
        *findResponseIdentifiers = NULL;
        status->setStatus(STATUS_Success);

        return (EC_Normal);
    }

    somi::dsi::node* r = m_result_records[m_result_pos].get();

    *findResponseIdentifiers = new DcmDataset;
    if (*findResponseIdentifiers != NULL)
    {
        unsigned int dfnm_tag
            = (static_cast<unsigned int>(DCM_SomiFindNumMatched.getGroup()) << 16) | DCM_SomiFindNumMatched.getElement();

        if (r->findi(dfnm_tag, -1) == 0)
        {
            size_t n = m_result_records.size() - m_result_query_offset;
            r->add(dfnm_tag, static_cast<int>(n), somi::dsi::DSI_EVR_UL);
        }

        /*** Put responses
         **/

        r->copyToDataset(*findResponseIdentifiers);

#ifdef DEBUG
        if (debugLevelVerbosity())
        {
            COUT << "DB: findResponseIdentifiers:" << std::endl;
            (*findResponseIdentifiers)->print(COUT);
        }
#endif
    }

    if (m_result_limit)
        m_result_limit--;

    m_result_pos++;

    return EC_Normal;
}

OFCondition SomiDcmDb::cancelWorklistRequest(DcmQueryRetrieveDatabaseStatus* status)
{
    status->setStatus(STATUS_FIND_Cancel_MatchingTerminatedDueToCancelRequest);

    return (EC_Normal);
}

OFCondition SomiDcmDb::startUPSWorklistRequest([[maybe_unused]] const char* SOPClassUID,
    DcmDataset& findRequestIdentifiers,
    DcmQueryRetrieveDatabaseStatus* status,
    unsigned int nMaxRecordsInResult)
{
    reset();

    deDicomQuery queryParameters;
    chainLog(&queryParameters);

    queryParameters.open(findRequestIdentifiers, "(7D73,10A8)", "desc");
    bool hasSOMIFields = queryParameters.cleanup(findRequestIdentifiers);

    somi::dsi::node findRequestList;
    findRequestList.create();

    bool res = buildWorklistReqObjects(findRequestList, findRequestIdentifiers, TbWorklistAttr, NbWorklistAttr);

    if (res)
    {
#ifndef _DSI_TEST_ENVIRONMENT_
        _somiLOG_INFO("Dumping Worklist request:");
        findRequestList.dump(
            [this](const auto& msg)
            {
                _somiLOG_INFO(msg);
            });
#endif
    }

    auto storage = getStorageManager()->getStorageByName(m_storageName);

    if (!storage)
    {
        _somiLOG_ERR("failed to open dicom storage");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to open dicom storage");
        return EC_QRLocalDatabaseError;
    }

    unsigned int queryLimit = nMaxRecordsInResult;

    if (queryParameters.limit_of() > 0)
    {
        queryLimit = queryParameters.limit_of();
    }

    bool findResultSorted = false;
    bool findResultMatched = false;

    std::list<std::pair<std::string, std::string>> dbFindResult;

    if (!storage->cfind_worklist(queryParameters, findRequestList, dbFindResult, findResultSorted, findResultMatched))
    {
        _somiLOG_ERR("failed to search in storage db");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to search in storage db");
        return EC_QRLocalDatabaseError;
    }

    _somiVLOG_DEBUG("Preliminary Worklist C-FIND result contains %u records, sorted=%s, matched=%s",
        static_cast<unsigned int>(dbFindResult.size()),
        findResultSorted ? "YES" : "NO",
        findResultMatched ? "YES" : "NO");

    if (findResultSorted)
    {
        // speed optimized branch of the c-find for preliminary sorted (using database engine) results
        unsigned int offset = queryParameters.offset_of();
        unsigned int limit = queryLimit;

        _somiVLOG_DEBUG("use pre-sort optimization + offset: %u, limit: %u", offset, limit);

        unsigned int real_num_matched = 0;
        unsigned int num_matched = static_cast<unsigned int>(dbFindResult.size());

        for (const auto& w : dbFindResult)
        {
            if (findResultMatched && offset > 0)
            {
                offset--;
            }
            else
            {
                somi::dsi::node worklistObj;
                if (!worklistObj.read(w.second, true).good())
                {
                    _somiVLOG_WARN("Could not read worklist file %s properly. File will be ignored.", w.second.c_str());
                }
                else
                {
                    bool MatchFound = false;

                    OFCondition cond = EC_Normal;

                    if (!findResultMatched)
                    {
                        cond = worklistCompare(findRequestList, &worklistObj, MatchFound);
                    }
                    else
                        MatchFound = true;

                    if (cond.good() && MatchFound)
                    {
                        if (!findResultMatched && offset > 0)
                        {
                            offset--;
                        }
                        else
                        {
                            std::unique_ptr<somi::dsi::node> result = std::make_unique<somi::dsi::node>();

                            result->create();
                            result->copy(worklistObj, NULL, true);

                            result->add(DCM_SOPInstanceUID, w.first, 1, EVR_UI);
                            result->remove(DCM_TransactionUID);
                            m_result_records.emplace_back(std::move(result));
                            real_num_matched++;
                            if (limit)
                            {
                                if (limit == 1)
                                {
                                    break;
                                }
                                else
                                    limit--;
                            }
                        }
                    }
                }
            }
        }
        if (queryLimit > 0 && real_num_matched < queryLimit)
        {
            num_matched = real_num_matched;
        }

        if (hasSOMIFields)
        {
            for (size_t i = 0; i < m_result_records.size(); i++)
            {
                m_result_records[i]->add(DCM_SomiFindNumMatched, static_cast<int>(num_matched), EVR_UL);
            }
        }
        m_result_pos = 0;
    }
    else
    {
        // slow ineffective access and sort is here
        for (const auto& w : dbFindResult)
        {
            somi::dsi::node worklistObj;
            if (!worklistObj.read(w.second, true).good())
            {
                _somiVLOG_WARN("Could not read worklist file %s properly. File will be ignored.", w.second.c_str());
            }
            else
            {
                bool MatchFound = false;

                if (hasSOMIFields)
                {
                    // nextWorklistResponse method will update this field
                    worklistObj.add(DCM_SomiFindNumMatched, 0, EVR_UL);
                }

                OFCondition cond = worklistCompare(findRequestList, &worklistObj, MatchFound);

                if (cond.good() && MatchFound)
                {
                    std::unique_ptr<somi::dsi::node> result = std::make_unique<somi::dsi::node>();

                    result->create();
                    result->copy(worklistObj, NULL, true);

                    result->add(DCM_SOPInstanceUID, w.first, 1, EVR_UI);
                    result->remove(DCM_TransactionUID);
                    m_result_records.emplace_back(std::move(result));
                }
            }
        }
        queryParameters.sort(m_result_records);
        m_result_pos = queryParameters.offset_of();
    }

    m_result_query_limit = m_result_limit = queryLimit ? queryLimit + 1 : 0;
    m_result_query_offset = m_result_pos;

    _somiVLOG_WARN("Fetch Worklist c-find records, offset %u, limit %u, %" SIZE_T_FMT "u records",
        m_result_pos,
        m_result_limit ? m_result_limit - 1 : 0,
        m_result_records.size());

    // m_targetCS;

    return (EC_Normal);
}

OFCondition SomiDcmDb::nextUPSWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status)
{
    OFCondition cond = EC_Normal;

    if (m_result_pos >= m_result_records.size() || m_result_limit == 1)
    {
        *findResponseIdentifiers = NULL;
        status->setStatus(STATUS_Success);

        return (EC_Normal);
    }

    somi::dsi::node* r = m_result_records[m_result_pos].get();

    *findResponseIdentifiers = new DcmDataset;
    if (*findResponseIdentifiers != NULL)
    {
        unsigned int dfnm_tag
            = (static_cast<unsigned int>(DCM_SomiFindNumMatched.getGroup()) << 16) | DCM_SomiFindNumMatched.getElement();

        if (r->findi(dfnm_tag, -1) == 0)
        {
            size_t n = m_result_records.size() - m_result_query_offset;
            r->add(dfnm_tag, static_cast<int>(n), somi::dsi::DSI_EVR_UL);
        }

        /*** Put responses
         **/

        r->copyToDataset(*findResponseIdentifiers);

#ifdef DEBUG
        if (debugLevelVerbosity())
        {
            COUT << "DB: findResponseIdentifiers:" << std::endl;
            (*findResponseIdentifiers)->print(COUT);
        }
#endif
    }

    if (m_result_limit)
        m_result_limit--;

    m_result_pos++;

    return EC_Normal;
}

OFCondition SomiDcmDb::cancelUPSWorklistRequest(DcmQueryRetrieveDatabaseStatus* status)
{
    status->setStatus(STATUS_FIND_Cancel_MatchingTerminatedDueToCancelRequest);

    return (EC_Normal);
}

OFCondition SomiDcmDb::startMoveRequest(const char* SOPClassUID,
    DcmDataset& moveRequestIdentifiers,
    DcmQueryRetrieveDatabaseStatus* status,
    std::unordered_map<std::string, std::unordered_map<std::string, int>>* SOPClassesAndTheirTransferSyntaxes,
    unsigned int nMaxRecordsInResult)
{
    OFCondition cond;
    DE_QUERY_LEVEL qLevel = PATIENT_LEVEL;  // highest legal level for a query in the current model
    DE_QUERY_LEVEL lLevel = IMAGE_LEVEL;    // lowest legal level for a query in the current model
    bool qrLevelFound = false;

    reset();

    if (strcmp(SOPClassUID, UID_MOVEPatientRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_ROOT;
    else if (strcmp(SOPClassUID, UID_MOVEStudyRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = STUDY_ROOT;
#ifndef NO_PATIENTSTUDYONLY_SUPPORT
    else if (strcmp(SOPClassUID, UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_STUDY;
#endif
#ifndef NO_GET_SUPPORT
    /* experimental support for GET */
    else if (strcmp(SOPClassUID, UID_GETPatientRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_ROOT;
    else if (strcmp(SOPClassUID, UID_GETStudyRootQueryRetrieveInformationModel) == 0)
        rootLevel_ = STUDY_ROOT;
#ifndef NO_PATIENTSTUDYONLY_SUPPORT
    else if (strcmp(SOPClassUID, UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel) == 0)
        rootLevel_ = PATIENT_STUDY;
#endif
#endif
    else
    {
        status->setStatus(STATUS_MOVE_Failed_SOPClassNotSupported);
        return EC_QRLocalDatabaseError;
    }

    deDicomQuery queryParameters;
    chainLog(&queryParameters);

    queryParameters.open(moveRequestIdentifiers, "(7D73,1030)", "desc");
    queryParameters.cleanup(moveRequestIdentifiers);

    /**** Parse Identifiers in the Dicom Object
    **** Find Query Level and contruct a list
    **** of query identifiers
    ***/

    somi::dsi::node moveRequestList;

    moveRequestList.create();

    unsigned long elemCount = moveRequestIdentifiers.card();
    for (unsigned long elemIndex = 0; elemIndex < elemCount; elemIndex++)
    {
        DcmElement* dcelem = moveRequestIdentifiers.getElement(elemIndex);

        DcmTagKey XTag = dcelem->getTag().getXTag();
        if (XTag == DCM_QueryRetrieveLevel || DB_TagSupported(XTag))
        {
            /** If element is the Query Level, store it in handle
             */
            if (XTag == DCM_QueryRetrieveLevel)
            {
                char* pc;
                char level[50];

                cond = dcelem->getString(pc);

                if (cond.good())
                {
                    size_t level_len = (dcelem->getLength() < 50) ? dcelem->getLength() : 49;
                    strncpy(level, pc, level_len);
                    level[level_len] = 0;
                    /*** Skip this two lines if you want strict comparison
                     **/
                    for (pc = level; *pc; pc++)
                        *pc = ((*pc >= 'a') && (*pc <= 'z')) ? 'A' - 'a' + *pc : *pc;

                    if (strncmp(level, PATIENT_LEVEL_STRING, strlen(PATIENT_LEVEL_STRING)) == 0)
                        queryLevel_ = PATIENT_LEVEL;
                    else if (strncmp(level, STUDY_LEVEL_STRING, strlen(STUDY_LEVEL_STRING)) == 0)
                        queryLevel_ = STUDY_LEVEL;
                    else if (strncmp(level, SERIE_LEVEL_STRING, strlen(SERIE_LEVEL_STRING)) == 0)
                        queryLevel_ = SERIE_LEVEL;
                    else if (strncmp(level, IMAGE_LEVEL_STRING, strlen(IMAGE_LEVEL_STRING)) == 0)
                        queryLevel_ = IMAGE_LEVEL;
                    else
                    {
                        _somiVLOG_DEBUG("startFindRequest() : Illegal query level (%s)", level);
                        status->setStatus(STATUS_MOVE_Failed_UnableToProcess);
                        return EC_QRLocalDatabaseError;
                    }
                }
                else
                {
                    _somiVLOG_DEBUG("startFindRequest() : Failed to get query level (%s)", cond.text());
                    status->setStatus(STATUS_MOVE_Failed_UnableToProcess);
                    return EC_QRLocalDatabaseError;
                }
                qrLevelFound = true;
            }
            else
            {
                /** Else it is a query identifier.
                ** Append it to our RequestList if it is supported
                */
                moveRequestList.addDcmElement(*dcelem);
            }
        }
    }

    if (!qrLevelFound)
    {
        /* The Query/Retrieve Level is missing */
        _somiLOG_ERR("DB_startMoveRequest(): missing Query/Retrieve Level");

        if (status)
        {
            status->setStatus(STATUS_MOVE_Failed_IdentifierDoesNotMatchSOPClass);
            status->putErrorComments("DB_startMoveRequest(): missing Query/Retrieve Level");
        }

        return EC_QRLocalDatabaseError;
    }

    switch (rootLevel_)
    {
        case PATIENT_ROOT:
            qLevel = PATIENT_LEVEL;
            lLevel = IMAGE_LEVEL;
            break;
        case STUDY_ROOT:
            qLevel = STUDY_LEVEL;
            lLevel = IMAGE_LEVEL;
            break;
        case PATIENT_STUDY:
            qLevel = PATIENT_LEVEL;
            lLevel = STUDY_LEVEL;
            break;
    }

    unsigned int queryLimit = 0;

    switch (queryLevel_)
    {
        case PATIENT_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case STUDY_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case SERIE_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case IMAGE_LEVEL:
            queryLimit = nMaxRecordsInResult;
            break;
        case WORKLIST_LEVEL:
            break;
    }

    if (queryParameters.limit_of() > 0)
    {
        queryLimit = queryParameters.limit_of();
    }

    /**** Test the consistency of the request list
    ***/

    if (m_doCheckMoveIdentifier)
    {
        cond = testMoveRequestList(moveRequestList, queryLevel_, qLevel, lLevel);
        if (cond != EC_Normal)
        {
            _somiLOG_WARN("DB_startMoveRequest () : STATUS_MOVE_Failed_IdentifierDoesNotMatchSOPClass - Invalid RequestList");
            status->setStatus(STATUS_MOVE_Failed_IdentifierDoesNotMatchSOPClass);
            status->putErrorComments(cond.text());

            return (cond);
        }
    }
    // do find...
    std::list<std::pair<std::string, std::string>> dbFindResult;

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        _somiLOG_ERR("dicom storage is not opened!");
        status->setStatus(STATUS_MOVE_Failed_UnableToProcess);
        return EC_QRLocalDatabaseError;
    }

    bool findResultSorted = false, findResultMatched = false;

    if (!storage->cfind(
            queryParameters, rootLevel_, queryLevel_, moveRequestList, dbFindResult, findResultSorted, findResultMatched))
    {
        _somiLOG_ERR("failed to search in storage db");
        status->setStatus(STATUS_FIND_Failed_UnableToProcess);
        status->putErrorComments("failed to search in storage db");
        return EC_QRLocalDatabaseError;
    }

    _somiVLOG_DEBUG("Preliminary C-MOVE result contains %zu records, sorted=%s, matched=%s",
        dbFindResult.size(),
        findResultSorted ? "YES" : "NO",
        findResultMatched ? "YES" : "NO");

    std::string studyUID, imageUID;

    if (findResultSorted)
    {
        // speed optimized branch of the c-find for preliminary sorted (using database engine) results
        std::map<std::string, int> dupStudies;

        size_t limit = queryLimit;

        for (const auto& w : dbFindResult)
        {
            studyUID = w.first;
            imageUID = w.second;

            SomiStorageStudy* study = storage->getStudy(studyUID, false);
            if (study)
            {
                SomiStorageItemLocker lock(study, false, false, true);
                std::unique_ptr<SomiStorageImage> imu;

                if (queryLevel_ > STUDY_LEVEL)
                {
                    imu = study->allocImage(true, imageUID, false);
                }
                else
                {
                    imu = study->allocImage(true, "", false);
                }

                somi::dsi::node* object;

                if (imu && (object = imu->getDSI()))
                {
                    bool MatchFound = false;
                    // emulate ModalitiesInStudy field to process it later in compare proc
                    object->add(0x00080061, object->findString(0x00080060));
                    cond = moveHierarchicalCompare(moveRequestList, *object, qLevel, qLevel, MatchFound);
                    if (cond != EC_Normal)
                    {
                        //_somiVLOG_DEBUG("Object %s:%s has been filtered by additional dismatch [%s]", studyUID.c_str(),
                        // imageUID.c_str(), cond.text());
                        break;
                    }

                    if (MatchFound)
                    {
                        if (dupStudies.find(studyUID) == dupStudies.end())
                        {
                            if (limit > 0 && dupStudies.size() >= limit)
                                break;

                            dupStudies[studyUID] = 1;
                            if (SOPClassesAndTheirTransferSyntaxes)
                            {
                                if (!study->getListOfImageSOPClassesAndTransferSyntaxes(*SOPClassesAndTheirTransferSyntaxes))
                                {
                                    _somiVLOG_ERR("C-Move: Can't get list of SOP/Tr.Syntaxes, storage %s, study %s, skip it",
                                        storage->getName().c_str(),
                                        study->getUID().c_str());
                                }
                                else {}
                            }
                        }

                        uint64_t s_cid = 0;

                        somi::net::Address src_addr;
                        somi::net::Address local_addr;

                        study->getSourceCID(s_cid, 0);
                        study->getSourceAE(src_addr, 0);
                        study->getLocalAE(local_addr);

                        switch (queryLevel_)
                        {
                            case SERIE_LEVEL:
                            {
                                // get list of series images
                                std::vector<somi::storage::ObjectInfo> objects;
                                study->getListOfSeriesImages(object->findString(0x0020000e, ""), objects);

                                // load series objects to the result array
                                for (const auto& oi : objects)
                                {
                                    std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                    r->create(256, 256, 512);
                                    r->copy(*object, &moveRequestList, false);

                                    r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                    r->add("path"sv, oi.path);
                                    r->add(0x00020010, oi.xfr);
                                    r->add(0x00080018, oi.uid);

                                    r->add64("cid"sv, s_cid);
                                    r->add("caller"sv, src_addr.toString());
                                    r->add("callee"sv, local_addr.toString());

                                    m_result_records.emplace_back(std::move(r));
                                }
                            }
                            break;
                            case IMAGE_LEVEL:
                            {
                                // nothing todo ->cfind() loaded list of images
                                std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                r->create(256, 256, 512);
                                r->copy(*object, &moveRequestList, false);

                                r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                r->add("path"sv, study->pathObject(imageUID));
                                r->add(0x00020010, object->findString(0x00020010));
                                r->add(0x00080018, imageUID);

                                r->add64("cid"sv, s_cid);
                                r->add("caller"sv, src_addr.toString());
                                r->add("callee"sv, local_addr.toString());

                                m_result_records.emplace_back(std::move(r));
                            }
                            break;
                            default:
                            {
                                // get list of study images
                                std::vector<somi::storage::ObjectInfo> objects;

                                study->getListOfImages(objects);

                                for (const auto& oi : objects)
                                {
                                    std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                    r->create(256, 256, 512);
                                    r->copy(*object, &moveRequestList, false);

                                    r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                    r->add("path"sv, oi.path);
                                    r->add(0x00020010, oi.xfr);
                                    r->add(0x00080018, oi.uid);

                                    r->add64("cid"sv, s_cid);
                                    r->add("caller"sv, src_addr.toString());
                                    r->add("callee"sv, local_addr.toString());

                                    m_result_records.emplace_back(std::move(r));
                                }
                            }
                        }
                    }
                }
                else
                {
                    _somiVLOG_WARN("Failed to allocate object for %s:%s", studyUID.c_str(), imageUID.c_str());
                }
            }
            else
            {
                _somiVLOG_WARN("Failed to open study %s", studyUID.c_str());
            }
        }
    }
    else
    {
        // slow ineffective access and sort is here
        std::map<std::string, int> dupStudies;

        for (const auto& w : dbFindResult)
        {
            studyUID = w.first;
            imageUID = w.second;

            SomiStorageStudy* study = storage->getStudy(studyUID, false);
            if (study)
            {
                SomiStorageItemLocker lock(study, false, false, true);
                std::unique_ptr<SomiStorageImage> imu;

                if (queryLevel_ > STUDY_LEVEL)
                {
                    imu = study->allocImage(true, imageUID, false);
                }
                else
                {
                    imu = study->allocImage(true, "", false);
                }

                somi::dsi::node* object;

                if (imu && (object = imu->getDSI()))
                {
                    bool MatchFound = false;
                    // emulate ModalitiesInStudy field to process it later in compare proc
                    object->add(0x00080061, object->findString(0x00080060));
                    cond = moveHierarchicalCompare(moveRequestList, *object, qLevel, qLevel, MatchFound);
                    if (cond != EC_Normal)
                    {
                        //_somiVLOG_DEBUG("Object %s:%s has been filtered by additional dismatch [%s]", studyUID.c_str(),
                        // imageUID.c_str(), cond.text());
                        break;
                    }

                    if (MatchFound)
                    {
                        if (dupStudies.try_emplace(studyUID, 1).second)
                        {
                            if (SOPClassesAndTheirTransferSyntaxes)
                            {
                                if (!study->getListOfImageSOPClassesAndTransferSyntaxes(*SOPClassesAndTheirTransferSyntaxes))
                                {
                                    _somiVLOG_ERR("C-Move: Can't get list of SOP/Tr.Syntaxes, storage %s, study %s, skip it",
                                        storage->getName().c_str(),
                                        study->getUID().c_str());
                                }
                                else {}
                            }
                        }

                        uint64_t s_cid = 0;
                        study->getSourceCID(s_cid, 0);

                        somi::net::Address src_addr;
                        somi::net::Address local_addr;
                        study->getSourceAE(src_addr, 0);
                        study->getLocalAE(local_addr);

                        switch (queryLevel_)
                        {
                            case SERIE_LEVEL:
                            {
                                // get list of series images
                                std::vector<somi::storage::ObjectInfo> objects;
                                study->getListOfSeriesImages(object->findString(0x0020000e, ""), objects);

                                // load series objects to the result array
                                for (const auto& oi : objects)
                                {
                                    std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                    r->create(256, 256, 512);
                                    r->copy(*object, &moveRequestList, false);

                                    r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                    r->add(0x00080018, oi.uid);
                                    r->add(0x00020010, oi.xfr);
                                    r->add("path"sv, oi.path);

                                    r->add64("cid"sv, s_cid);
                                    r->add("caller"sv, src_addr.toString());
                                    r->add("callee"sv, local_addr.toString());

                                    m_result_records.emplace_back(std::move(r));
                                }
                            }
                            break;
                            case IMAGE_LEVEL:
                            {
                                // nothing todo ->cfind() loaded list of images
                                std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                r->create(256, 256, 512);
                                r->copy(*object, &moveRequestList, false);

                                r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                r->add("path"sv, study->pathObject(imageUID));
                                r->add(0x00020010, object->findString(0x00020010));
                                r->add(0x00080018, imageUID);

                                r->add64("cid"sv, s_cid);
                                r->add("caller"sv, src_addr.toString());
                                r->add("callee"sv, local_addr.toString());

                                m_result_records.emplace_back(std::move(r));
                            }
                            break;
                            default:
                            {
                                // get list of study images
                                std::vector<somi::storage::ObjectInfo> objects;

                                study->getListOfImages(objects);

                                for (const auto& oi : objects)
                                {
                                    std::unique_ptr<somi::dsi::node> r = std::make_unique<somi::dsi::node>();

                                    r->create(256, 256, 512);
                                    r->copy(*object, &moveRequestList, false);

                                    r->add64("created"sv, study->getIndex()->findu64("created"sv, 0));
                                    r->add("path"sv, oi.path);
                                    r->add(0x00020010, oi.xfr);
                                    r->add(0x00080018, oi.uid);

                                    r->add64("cid"sv, s_cid);
                                    r->add("caller"sv, src_addr.toString());
                                    r->add("callee"sv, local_addr.toString());

                                    m_result_records.emplace_back(std::move(r));
                                }
                            }
                        }
                    }
                }
                else
                {
                    _somiVLOG_WARN("Failed to allocate object for %s:%s", studyUID.c_str(), imageUID.c_str());
                }
            }
            else
            {
                _somiVLOG_WARN("Failed to open study %s", studyUID.c_str());
            }
        }
        queryParameters.sort(m_result_records);
    }

    m_result_pos = 0;

    size_t NumberRemainOperations = (m_result_records.size() - m_result_pos);

#if 0
    // disable limits for C-Move, fix it later!
    // queryLimit = 0;
    m_result_limit = 0;  // queryLimit ? queryLimit + 1 : 0;
    if (m_result_limit && NumberRemainOperations >= m_result_limit)
    {
        NumberRemainOperations = m_result_limit - 1;
    }
#endif

    if (NumberRemainOperations > 0)
    {
        status->setStatus(STATUS_Pending);
    }
    else
    {
        status->setStatus(STATUS_Success);
    }

    return EC_Normal;
}

OFCondition SomiDcmDb::nextMoveResponse(somi::net::DicomSession& sopSession,
    std::string& SOPClassUID,
    std::string& TransferSyntaxUID,
    std::string& SOPInstanceUID,
    std::string& imageFileName,
    unsigned int* numberOfRemainingSubOperations,
    DcmQueryRetrieveDatabaseStatus* status)
{
    if (m_result_pos >= m_result_records.size() || m_result_limit == 1)
    {
        status->setStatus(STATUS_Success);

        return (EC_Normal);
    }

    size_t NumberRemainOperations = (m_result_records.size() - m_result_pos);
    if (m_result_limit > 1 && NumberRemainOperations >= m_result_limit)
    {
        NumberRemainOperations = m_result_limit - 1;
    }

    const somi::dsi::node* r = m_result_records[m_result_pos].get();

    sopSession = somi::net::DicomSession(r->findu64("cid"sv, 0),
        somi::net::Address(r->findString("caller"sv, "")),
        somi::net::Address(r->findString("callee"sv, "")));

    SOPInstanceUID = r->findString(0x00080018, "");
    TransferSyntaxUID = r->findString(0x00020010, "");

    // todo: find and fill sop class
    SOPClassUID = "";
    imageFileName = r->findString("path"sv, "");

    status->setStatus(STATUS_Pending);

    if (numberOfRemainingSubOperations != nullptr)
    {
        *numberOfRemainingSubOperations = static_cast<unsigned int>(--NumberRemainOperations);
    }
    m_result_pos++;

    if (m_result_limit)
        m_result_limit--;

    return EC_Normal;
}

OFCondition SomiDcmDb::cancelMoveRequest(DcmQueryRetrieveDatabaseStatus* status)
{
    status->setStatus(STATUS_MOVE_Cancel_SubOperationsTerminatedDueToCancelIndication);

    return EC_Normal;
}

OFCondition SomiDcmDb::pruneInvalidRecords()
{
    return EC_Normal;
}

void SomiDcmDb::setDebugLevel([[maybe_unused]] int debugLevel)
{
}

void SomiDcmDb::setIdentifierChecking(bool checkFind, bool checkMove)
{
    m_doCheckFindIdentifier = checkFind;
    m_doCheckMoveIdentifier = checkMove;
}

OFCondition SomiDcmDb::handleCommitmentRequest(
    DcmSequenceOfItems* list, DcmSequenceOfItems* successeded, DcmSequenceOfItems* failed, somi::list* studyList)
{
    std::string lastCheckedStudyUID, prevCheckedStudyUID;

    auto storage = getStorageManager()->getStorageByName(m_storageName);
    if (!storage)
    {
        char buf[256];
        snprintf(buf, sizeof(buf) - 1, "cannot get storage '%s'", m_storageName.c_str());

        return makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, buf);
    }

    /* iterate over all sequence items */
    for (unsigned long i = 0; i < list->card(); i++)
    {
        DcmItem* item = list->getItem(i);
        if (item != NULL)
        {
            /* get the SOP class and SOP instance UID */
            const char *sopClassUID, *instanceUID;

            if (item->findAndGetString(DCM_ReferencedSOPClassUID, sopClassUID).bad() || sopClassUID == NULL)
            {
                sopClassUID = "";
            }
            if (item->findAndGetString(DCM_ReferencedSOPInstanceUID, instanceUID).bad() || instanceUID == NULL)
            {
                instanceUID = "";
            }

            // okay, now check sopclass/instance in our database
            // just for test lets think that it is exist
            DcmItem* ditem = new DcmItem();

            ditem->putAndInsertOFStringArray(DCM_ReferencedSOPClassUID, sopClassUID);
            ditem->putAndInsertOFStringArray(DCM_ReferencedSOPInstanceUID, instanceUID);

            lastCheckedStudyUID = storage->findObjectStudy(instanceUID);

            bool object_is_available = false;

            if (lastCheckedStudyUID.length())
            {
                SomiStorageStudy* study = storage->getStudy(lastCheckedStudyUID, false);
                if (study)
                {
                    SomiStorageItemLocker lock(study, false, false, true);
                    if (study->hasObject(instanceUID, sopClassUID))
                        object_is_available = true;
                }
            }

            if (object_is_available)
            {
                successeded->insert(ditem);

                if (prevCheckedStudyUID != lastCheckedStudyUID)
                {
                    prevCheckedStudyUID = lastCheckedStudyUID;
                    if (studyList)
                    {
                        studyList->Add(lastCheckedStudyUID, "");
                    }
                }
            }
            else
            {
                ditem->putAndInsertUint16(DCM_FailureReason, STATUS_N_NoSuchObjectInstance);
                failed->insert(ditem);
            }
        }
    }

    return EC_Normal;
}

#define DBC_MAXSTRING 256

/* ========================= FIND ========================= */

/************
**      Try to match Two Dates
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchDate(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        // handle some strange cases (YYYYMMDD*)
        if (reqValues[r].length() == 9 && reqValues[r][8] == '*')
            reqValues[r] = reqValues[r].substr(0, 8);

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            long dicom_date = 0, query_date1 = 0;

            // not ranged compare
            if (reqValues[i].find_first_of('-') == std::string::npos)
            {
                if (unify_match)
                {
                    if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                        return true;
                }
                else
                {
                    if ((query_date1 = somi::strutil::DB_DateToLong(reqValues[r])) == 0)
                        return false;

                    if ((dicom_date = somi::strutil::DB_DateToLong(objValues[i])) == 0)
                        return false;

                    if (dicom_date == query_date1)
                        return true;
                }
            }

            /*** If first char is -
             **/

            if (reqValues[r][0] == '-')
            {
                std::string rightdate = reqValues[r].substr(1);

                if (rightdate.length() == 0)
                    return false;

                if ((dicom_date = somi::strutil::DB_DateToLong(objValues[i])) == 0
                    || (query_date1 = somi::strutil::DB_DateToLong(rightdate)) == 0)
                    return false;

                return dicom_date <= query_date1;
            }

            /*** If last char is -
             **/

            else if (reqValues[r][reqValues[r].length() - 1] == '-')
            {
                std::string leftdate = reqValues[r].substr(0, reqValues[r].length() - 1);

                if (leftdate.length() == 0)
                    return false;

                if ((dicom_date = somi::strutil::DB_DateToLong(objValues[i])) == 0
                    || (query_date1 = somi::strutil::DB_DateToLong(leftdate)) == 0)
                    return false;

                return dicom_date >= query_date1;
            }
            else
            {
                size_t pos = reqValues[r].find_first_of('-');

                if (pos == std::string::npos)
                    return false;

                std::string leftdate = reqValues[r].substr(0, pos);
                std::string rightdate = reqValues[r].substr(pos + 1);
                long query_date2;

                if ((dicom_date = somi::strutil::DB_DateToLong(objValues[i])) == 0
                    || (query_date1 = somi::strutil::DB_DateToLong(leftdate)) == 0
                    || (query_date2 = somi::strutil::DB_DateToLong(rightdate)) == 0)
                    return false;

                return ((dicom_date >= query_date1) && (dicom_date <= query_date2));
            }
        }
    }

    return false;
}

/************
**      Try to match Two Times
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchTime(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        // handle some strange cases (HHMMSS*)
        if (reqValues[r].length() == 7 && reqValues[r][6] == '*')
            reqValues[r] = reqValues[r].substr(0, 6);

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            double dicom_time = 0, query_time1 = 0;

            // not ranged compare
            if (reqValues[i].find_first_of('-') == std::string::npos)
            {
                if (unify_match)
                {
                    if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                        return true;
                }
                else
                {
                    query_time1 = somi::strutil::DB_TimeToDouble(reqValues[r]);
                    dicom_time = somi::strutil::DB_TimeToDouble(objValues[i]);

                    if (dicom_time == query_time1)
                        return true;
                }
            }

            /*** If first char is -
             **/

            if (reqValues[r][0] == '-')
            {
                std::string rightTime = reqValues[r].substr(1);

                if (rightTime.length() == 0)
                    return false;

                dicom_time = somi::strutil::DB_TimeToDouble(objValues[i]);
                query_time1 = somi::strutil::DB_TimeToDouble(rightTime);

                return dicom_time <= query_time1;
            }

            /*** If last char is -
             **/

            else if (reqValues[r][reqValues[r].length() - 1] == '-')
            {
                std::string leftTime = reqValues[r].substr(0, reqValues[r].length() - 1);

                if (leftTime.length() == 0)
                    return false;

                dicom_time = somi::strutil::DB_TimeToDouble(objValues[i]);
                query_time1 = somi::strutil::DB_TimeToDouble(leftTime);

                return dicom_time >= query_time1;
            }
            else
            {
                size_t pos = reqValues[r].find_first_of('-');

                if (pos == std::string::npos)
                    return false;

                std::string leftTime = reqValues[r].substr(0, pos);
                std::string rightTime = reqValues[r].substr(pos + 1);

                dicom_time = somi::strutil::DB_TimeToDouble(objValues[i]);
                query_time1 = somi::strutil::DB_TimeToDouble(leftTime);
                double query_time2 = somi::strutil::DB_TimeToDouble(rightTime);

                return ((dicom_time >= query_time1) && (dicom_time <= query_time2));
            }
        }
    }

    return false;
}

/************
**      Try to match Two DateTimes
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchDateTime(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            time_t dicom_timestamp = 0, query_timestamp1 = 0;

            /*** If first char is -
             **/

            if (reqValues[r][0] == '-')
            {
                std::string rightDate = reqValues[r].substr(1);

                if (rightDate.length() == 0)
                    return false;

                if (rightDate.length() == 8)
                    rightDate += "235959";

                if (!dtvr2epoch(dicom_timestamp, objValues[i]) || !dtvr2epoch(query_timestamp1, rightDate))
                    return false;

                return dicom_timestamp <= query_timestamp1;
            }

            /*** If last char is -
             **/

            else if (reqValues[r][reqValues[r].length() - 1] == '-')
            {
                std::string leftDate = reqValues[r].substr(0, reqValues[r].length() - 1);

                if (leftDate.length() == 0)
                    return false;

                if (leftDate.length() == 8)
                    leftDate += "000000";

                if (!dtvr2epoch(dicom_timestamp, objValues[i]) || !dtvr2epoch(query_timestamp1, leftDate))
                    return false;

                return dicom_timestamp >= query_timestamp1;
            }
            else
            {
                size_t dpos = 0;
                for (dpos = reqValues[i].length(); dpos > 0; dpos--)
                {
                    if (reqValues[i][dpos - 1] == '-')
                    {
                        if ((reqValues[i].length() - dpos) > 6)
                            break;
                    }
                }

                time_t query_timestamp2;

                // not ranged compare
                if (dpos == 0)
                {
                    if (unify_match)
                    {
                        if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                            return true;
                    }
                    else
                    {
                        if (!dtvr2epoch(dicom_timestamp, objValues[i]))
                            return false;

                        if (reqValues[r].length() == 8)
                        {
                            if (!dtvr2epoch(query_timestamp1, reqValues[r] + "000000"))
                                return false;
                            if (!dtvr2epoch(query_timestamp2, reqValues[r] + "235959"))
                                return false;

                            if (dicom_timestamp >= query_timestamp1 && dicom_timestamp <= query_timestamp2)
                                return true;
                        }
                        else
                        {
                            if (!dtvr2epoch(query_timestamp1, reqValues[r]))
                                return false;

                            if (dicom_timestamp == query_timestamp1)
                                return true;
                        }
                    }
                }
                else
                {
                    std::string rightDate = reqValues[r].substr(dpos);
                    if (rightDate.length() == 8)
                        rightDate += "235959";

                    std::string leftDate = reqValues[r].substr(0, dpos - 1);
                    if (leftDate.length() == 8)
                        leftDate += "000000";

                    if (!dtvr2epoch(dicom_timestamp, objValues[i]) || !dtvr2epoch(query_timestamp1, leftDate)
                        || !dtvr2epoch(query_timestamp2, rightDate))
                        return false;

                    return ((dicom_timestamp >= query_timestamp1) && (dicom_timestamp <= query_timestamp2));
                }
            }
        }
    }

    return false;
}

/************
**      Try to match Two UID
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchUID(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            if (!unify_match)
            {
                if (reqValues[r] == objValues[i])
                    return true;
            }
            else
            {
                if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                    return true;
            }
        }
    }

    return false;
}

/************
**      Try to match Two Strings
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchStrings(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            if (!unify_match)
            {
                if (DB_StringNoCaseCompare(reqValues[r], objValues[i]))
                    return true;
            }
            else
            {
                if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                    return true;
            }
        }
    }

    return false;
}

/************
**      Try to match Two Modalities
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/
int matchModalities(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> reqValues;
    std::vector<std::string> objValues;

    modDSI.getStrings(mod, reqValues, true);

    if (reqValues.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, objValues, true);

    if (!objValues.size())
    {
        // simulate empty value for non existing fields
        objValues.push_back("");
    }

    for (size_t r = 0; r < reqValues.size(); r++)
    {
        if (reqValues[r].length() == 0 || (reqValues[r].length() == 1 && reqValues[r][0] == '*'))
            return true;

        bool unify_match = reqValues[r].find_first_of("*?") != std::string::npos;

        for (size_t i = 0; i < objValues.size(); i++)
        {
            if (!unify_match)
            {
                if (DB_StringNoCaseCompare(reqValues[r], objValues[i]))
                    return true;
            }
            else
            {
                if (DB_StringUnify(reqValues[r].c_str(), objValues[i].c_str()))
                    return true;
            }
        }
    }

    return false;
}

/************
**      Try to match Two Unknown elements
**      Strict comparaison is applied
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int matchOther(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    std::vector<std::string> matches;
    std::vector<std::string> values;

    modDSI.getStrings(mod, matches, true);

    if (matches.size() == 0)
        return true;

    if (elt)
        eltDSI->getStrings(elt, values, true);

    if (!values.size())
    {
        // simulate empty value for non existing fields
        values.push_back("");
    }

    for (size_t i = 0; i < matches.size(); i++)
    {
        if (matches[i].length() == 0 || (matches[i].length() == 1 && matches[i][0] == '*'))
            return true;

        bool wildcard = true;

        if (matches[i].find_first_of('*') == std::string::npos && matches[i].find_first_of('?') == std::string::npos)
            wildcard = false;

        for (size_t j = 0; j < values.size(); j++)
        {
            if (!wildcard)
            {
                if (DB_StringNoCaseCompare(values[j], matches[i]))
                {
                    return true;
                }
            }
            else if (DB_StringUnify(matches[i].c_str(), values[j].c_str()))
            {
                return true;
            }
        }
    }
    return false;
}

/************
**      Try to match Two elements
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int dbmatch(const somi::dsi::node& modDSI,
    const somi::dsi::tag_item* mod,
    const somi::dsi::node* eltDSI,
    const somi::dsi::tag_item* elt)
{
    DB_KEY_CLASS keyClass = OTHER_CLASS;

    /*** If model length is 0
    *** Universal matching is applied : return always true
    **/

    if (mod->len == 0)
        return (true);

    //    if (!elt)
    //        return false;

    /*** Get the key class of the element
     **/

    DcmTagKey tagkey(static_cast<uint16_t>((mod->name >> 16) & 0xffff), static_cast<uint16_t>(mod->name & 0xffff));

    if (DB_GetTagKeyClass(tagkey, &keyClass).bad())
    {
        // get key class from VR
        DcmTag key(tagkey);
        DcmEVR evr = key.getEVR();

        if (evr == EVR_UNKNOWN)
        {
            evr = modDSI.get_tag_evr(mod);
        }

        switch (evr)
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
                keyClass = STRING_CLASS;
                break;

            /// date string
            case EVR_DA:
                /// date time string
                keyClass = DATE_CLASS;
                break;
            case EVR_DT:
                keyClass = DATETIME_CLASS;
                break;
            /// time string
            case EVR_TM:
                keyClass = TIME_CLASS;
                break;
            /// unique identifier
            case EVR_UI:
                keyClass = UID_CLASS;
                break;
            default:
                keyClass = OTHER_CLASS;
        }
    }

    switch (keyClass)
    {
        case DATE_CLASS:
            return matchDate(modDSI, mod, eltDSI, elt);

        case TIME_CLASS:
            return matchTime(modDSI, mod, eltDSI, elt);

        case DATETIME_CLASS:
            return matchDateTime(modDSI, mod, eltDSI, elt);

        case UID_CLASS:
            return matchUID(modDSI, mod, eltDSI, elt);

        case STRING_CLASS:
            return matchStrings(modDSI, mod, eltDSI, elt);

        case MODALITY_CLASS:
            return matchModalities(modDSI, mod, eltDSI, elt);

        case OTHER_CLASS:
            return matchOther(modDSI, mod, eltDSI, elt);
    }
    return false;
}
