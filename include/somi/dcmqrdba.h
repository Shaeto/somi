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

#ifndef NSSOMI_DCMQRDBA_H
#define NSSOMI_DCMQRDBA_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <dcmtk/ofstd/ofcond.h>

#include <somi/net/session.h>
#include <somi/utils/list.h>

#include <memory>
#include <unordered_map>

class DcmDataset;
class DcmQueryRetrieveDatabaseStatus;
class DcmSequenceOfItems;
class DcmFileFormat;

#ifndef MAXPATHLEN
#define MAXPATHLEN 1024
#endif

/** abstract base class for database handles. A database handle maintains
 *  a connection to a database and encapsulates database support for
 *  store, find and move/get operations.
 */
class DcmQueryRetrieveDatabaseHandle
{
public:
    /// default constructor
    DcmQueryRetrieveDatabaseHandle()
    {
    }

    /** Destructor. Destroys handle, cancels any ongoing
     *  request if necessary, deletes temporary files used for C-STORE and
     *  sub-operations of C-MOVE.
     */
    virtual ~DcmQueryRetrieveDatabaseHandle()
    {
    }

    /** store a corrupted data in special folder, may be useful for support team
     *  @param imageFileName file name (full path) of corrupted data
     *  @param imageDataSet corrupted data
     */
    virtual OFCondition logCorruptedData(const char* imageFileName, DcmDataset* imageDataSet) = 0;

    /** create a filename under which a DICOM object that is currently
     *  being received through a C-STORE operation can be stored.
     *  @param SOPClassUID SOP class UID of DICOM instance
     *  @param SOPInstanceUID SOP instance UID of DICOM instance
     *  @param newImageFileName file name is returned in this parameter.
     *    Memory must be provided by the caller and should be at least MAXPATHLEN+1
     *    characters. The file name generated should be an absolute file name.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition makeNewStoreFileName(
        const std::string& SOPClassUID, const std::string& SOPInstanceUID, std::string& newImageFileName)
        = 0;

    /** register the given DICOM object, which has been received through a C-STORE
     *  operation and stored in a file, in the database.
     *  @param SOPClassUID SOP class UID of DICOM instance
     *  @param SOPInstanceUID SOP instance UID of DICOM instance
     *  @param imageFileName file name (full path) of DICOM instance
     *  @param status pointer to DB status object in which a DIMSE status code
          suitable for use with the C-STORE-RSP message is set.
     *  @param isNew if true, the instance is marked as "new" in the database,
     *    if such a flag is maintained in the database.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition storeRequest(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        std::unique_ptr<DcmFileFormat> dff,
        uint64_t data_size,
        const somi::list& dataParams,
        bool& isNewImage,
        bool& isNewStudy,
        std::string& studyUID,
        std::string& objDescription)
        = 0;

    /** create new instance of Unified Procedure Step
     *  @param SOPInstanceUID SOP instance UID of UPS instance
     *  @param rqDataset a set of Attribute identifiers and values for UPS
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition upsCreateRequest(const std::string& SOPInstanceUID, DcmDataset& rqDataset) = 0;

    /** modify instance of Unified Procedure Step
     *  @param SOPInstanceUID SOP instance UID of UPS instance
     *  @param rqDataset a set of Attribute identifiers and values for UPS
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition upsUpdateRequest(const std::string& SOPInstanceUID, DcmDataset& rqDataset) = 0;

    /** retrieve instance of Unified Procedure Step
     *  @param SOPInstanceUID SOP instance UID of UPS instance
     *  @param upsDataset resulting set of Attributes identifies and values for UPS
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition upsRetrieveRequest(const std::string& SOPInstanceUID, DcmDataset& upsDataset) = 0;

    /** delete instance of Unified Procedure Step
     *  @param SOPInstanceUID SOP instance UID of UPS instance
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition upsDeleteRequest(const std::string& SOPInstanceUID) = 0;

    /** initiate FIND operation using the given SOP class UID (which identifies
     *  the query model) and DICOM dataset containing find request identifiers.
     *  @param SOPClassUID SOP class UID of query service, identifies Q/R model
     *  @param findRequestIdentifiers dataset containing request identifiers (i.e., the query)
     *    The caller retains responsibility for destroying the
     *    findRequestIdentifiers when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if any FIND responses will be generated or SUCCESS if no FIND responses will
     *    be generated (SUCCESS indicates the completion of a operation), or
     *    another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition startFindRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult)
        = 0;

    /** return the next available FIND response as a new DICOM dataset.
     *  @param findResponseIdentifiers DICOM dataset returned in this parameter.
     *    The caller is responsible for destroying the findResponseIdentifiers
     *    when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if more FIND responses will be generated or SUCCESS if no more
     *    FIND responses will be generated (SUCCESS indicates the completion of
     *    a operation), or another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition nextFindResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** cancel the ongoing FIND request, stop and reset every running operation
     *  associated with this request, delete existing temporary files.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition cancelFindRequest(DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** initiate WORKLIST-FIND operation using the given DICOM dataset containing find request identifiers.
     *  @param findRequestIdentifiers dataset containing request identifiers (i.e., the query)
     *    The caller retains responsibility for destroying the
     *    findRequestIdentifiers when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if any FIND responses will be generated or SUCCESS if no FIND responses will
     *    be generated (SUCCESS indicates the completion of a operation), or
     *    another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition startWorklistRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult)
        = 0;

    /** return the next available WORKLIST-FIND response as a new DICOM dataset.
     *  @param findResponseIdentifiers DICOM dataset returned in this parameter.
     *    The caller is responsible for destroying the findResponseIdentifiers
     *    when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if more FIND responses will be generated or SUCCESS if no more
     *    FIND responses will be generated (SUCCESS indicates the completion of
     *    a operation), or another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition nextWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** cancel the ongoing WORKLIST-FIND request, stop and reset every running operation
     *  associated with this request, delete existing temporary files.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition cancelWorklistRequest(DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** initiate UPS-WORKLIST-FIND operation using the given DICOM dataset containing find request identifiers.
     *  @param findRequestIdentifiers dataset containing request identifiers (i.e., the query)
     *    The caller retains responsibility for destroying the
     *    findRequestIdentifiers when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if any FIND responses will be generated or SUCCESS if no FIND responses will
     *    be generated (SUCCESS indicates the completion of a operation), or
     *    another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition startUPSWorklistRequest(const char* SOPClassUID,
        DcmDataset& findRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        unsigned int nMaxRecordsInResult)
        = 0;

    /** return the next available UPS-WORKLIST-FIND response as a new DICOM dataset.
     *  @param findResponseIdentifiers DICOM dataset returned in this parameter.
     *    The caller is responsible for destroying the findResponseIdentifiers
     *    when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set. Status will be
     *    PENDING if more FIND responses will be generated or SUCCESS if no more
     *    FIND responses will be generated (SUCCESS indicates the completion of
     *    a operation), or another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition nextUPSWorklistResponse(DcmDataset** findResponseIdentifiers, DcmQueryRetrieveDatabaseStatus* status)
        = 0;

    /** cancel the ongoing UPS-WORKLIST-FIND request, stop and reset every running operation
     *  associated with this request, delete existing temporary files.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-FIND-RSP message is set.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition cancelUPSWorklistRequest(DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** initiate MOVE operation using the given SOP class UID (which identifies
     *  the retrieve model) and DICOM dataset containing move request identifiers.
     *  @param SOPClassUID SOP class UID of retrieve service, identifies Q/R model
     *  @param moveRequestIdentifiers dataset containing request identifiers (i.e., the query)
     *    The caller retains responsibility for destroying the
     *    moveRequestIdentifiers when no longer needed.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-MOVE-RSP message is set. Status will be
     *    PENDING if any MOVE responses will be generated or SUCCESS if no MOVE responses will
     *    be generated (SUCCESS indicates the completion of a operation), or
     *    another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition startMoveRequest(const char* SOPClassUID,
        DcmDataset& moveRequestIdentifiers,
        DcmQueryRetrieveDatabaseStatus* status,
        std::unordered_map<std::string, std::unordered_map<std::string, int>>* SOPClassesAndTheirTransferSyntaxes,
        unsigned int nMaxRecordsInResult)
        = 0;

    /** Constructs the information required for the next available C-MOVE
     *  sub-operation (the image SOP class UID, SOP Instance UID and an
     *  imageFileName containing the requested data).
     *  @param SOPClassUID pointer to string of at least 65 characters into
     *    which the SOP class UID for the next DICOM object to be transferred is copied.
     *  @param SOPInstanceUID pointer to string of at least 65 characters into
     *    which the SOP instance UID for the next DICOM object to be transferred is copied.
     *  @param imageFileName pointer to string of at least MAXPATHLEN+1 characters into
     *    which the file path for the next DICOM object to be transferred is copied.
     *  @param numberOfRemainingSubOperations On return, this parameter will contain
     *     the number of suboperations still remaining for the request
     *     (this number is needed by move responses with PENDING status).
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-MOVE-RSP message is set. Status will be
     *    PENDING if more MOVE responses will be generated or SUCCESS if no more
     *    MOVE responses will be generated (SUCCESS indicates the completion of
     *    a operation), or another status code upon failure.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */

    virtual OFCondition nextMoveResponse(somi::net::DicomSession& sopSession,
        std::string& SOPClassUID,
        std::string& TransferSyntaxUID,
        std::string& SOPInstanceUID,
        std::string& imageFileName,
        unsigned int* numberOfRemainingSubOperations,
        DcmQueryRetrieveDatabaseStatus* status)
        = 0;

    /** cancel the ongoing MOVE request, stop and reset every running operation
     *  associated with this request, delete existing temporary files.
     *  @param status pointer to DB status object in which a DIMSE status code
     *    suitable for use with the C-MOVE-RSP message is set.
     *  @return EC_Normal upon normal completion, or some other OFCondition code upon failure.
     */
    virtual OFCondition cancelMoveRequest(DcmQueryRetrieveDatabaseStatus* status) = 0;

    /** Prune invalid records from the database.
     *  Records referring to non-existant image files are invalid.
     */
    virtual OFCondition pruneInvalidRecords() = 0;

    /** set the debug level.
     *  @param debug level, zero or nonzero
     */
    virtual void setDebugLevel(int debugLevel) = 0;

    /** Configure the DB module to perform (or not perform) checking
     *  of FIND and MOVE request identifiers. Default is no checking.
     *  @param checkFind checking for C-FIND parameters
     *  @param checkMove checking for C-MOVE parameters
     */
    virtual void setIdentifierChecking(bool checkFind, bool checkMove) = 0;

    virtual OFCondition handleCommitmentRequest(
        DcmSequenceOfItems* list, DcmSequenceOfItems* successeded, DcmSequenceOfItems* failed, somi::list* studyList = NULL)
        = 0;
};


/** abstract factory class. Instances of this class are able to create database
 *  handles for a given called application entity title.
 */
class DcmQueryRetrieveDatabaseHandleFactory
{
public:
    /** this method creates a new database handle instance on the heap and returns
     *  a pointer to it, along with a result that indicates if the instance was
     *  successfully initialized, i.e. connected to the database
     *  @param callingAETitle calling aetitle
     *  @param calledAETitle called aetitle
     *  @param result result returned in this variable
     *  @return pointer to database object, must not be NULL if result is EC_Normal.
     */
    virtual DcmQueryRetrieveDatabaseHandle* createDBHandle(
        const char* callingAETitle, const char* calledAETitle, OFCondition& result) const
        = 0;

    /** Virtual Destructor
     */
    virtual ~DcmQueryRetrieveDatabaseHandleFactory()
    {
    }
};

#endif