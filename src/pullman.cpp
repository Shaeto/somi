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

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>
#include <somi/pullman.h>
#include <somi/storages.h>
#include <somi/process.h>
#include <somi/priors.h>
#include <somi/utils/list.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/localaes.h>
#include <somi/dicom/scu.h>
#include <somi/utils/utils.h>
#include <somi/qrcbs.h> /* for class deQueryRetrieveStoreContext */
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcompat.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <somi/dcmqrdba.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/priorentry.h>
#include <somi/worker.h>
#include <memory>
#include <functional>
#include <initializer_list>
#include <list>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

BEGIN_EXTERN_C
END_EXTERN_C

// puller queue item
SomiDicomStudyPullerRequestParameters::SomiDicomStudyPullerRequestParameters(const std::string& studyUID,
    std::unordered_map<std::string, int> sopClasses,
    somi::net::Address callingAddress,
    somi::net::Address dstAddress,
    somi::net::Address srcAddress,
    somi::props::PriorEntry::ReqType reqType)
: m_studyUID(studyUID)
, m_studySOPClasses(sopClasses)
, m_callingAddress(callingAddress)
, m_srcAddress(srcAddress)
, m_dstAddress(dstAddress)
, m_reqType(reqType)
{
    m_name = "study uid='" + m_studyUID + "', source=[" + m_srcAddress.toString() + "], dest=[" + m_dstAddress.toString() + "]";

    setLogPrefix(m_name);
}

SomiDicomStudyPullerRequestParameters::~SomiDicomStudyPullerRequestParameters()
{
}

void SomiDicomStudyPullerRequestParameters::setStudySOPClasses(std::unordered_map<std::string, int> classes)
{
    m_studySOPClasses = classes;
}

std::unique_ptr<somi::dicom::scu> SomiDicomStudyPullerRequestParameters::getSCU() const
{
    std::unique_ptr<somi::dicom::scu> scu;

    OFCondition cond = getAES()->getRemoteAEManager()->openSCU(
        SomiAeRemoteManager::MatchType::kFull, m_callingAddress, m_srcAddress, scu, 0);

    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        return nullptr;
    }

    _somiLOG_INFO("Puller Sub-SCU is initialized");

    return scu;
}

// c-get pull callback
class SomiDcmPullGetCallback : public SomiDcmGetSCUCallback, public SomiLogger
{
public:
    /** constructor
     *  @param extractResponsesToFile if true, C-GET-RSP datasets will be stored as DICOM files
     *  @param cancelAfterNResponses if non-negative, a C-GET-CANCEL will be issued after the
     *    given number of incoming C-GET-RSP messages
     */
    SomiDcmPullGetCallback(somi::net::Address dstAddress);

    /** callback method that is called once for each incoming C-GET-RSP message.
     *  @param request DIMSE command of the original C-GET request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-GET response
     *  @param responseIdentifiers dataset of incoming C-GET response
     */
    void callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp) override;

    void callbackSubOp(T_ASC_Association* assoc,
        T_ASC_PresentationContextID presID,
        T_DIMSE_C_StoreRQ* request,
        T_DIMSE_BlockingMode blockMode,
        int timeout) override;

    void callbackData(const char* pData, size_t nSize) override;

    int getImagesReceived() const
    {
        return m_nImagesReceived;
    }

private:
    bool m_bitpreserving;
    int m_nImagesReceived;
    somi::net::Address m_dstAddress;
};

SomiDcmPullGetCallback::SomiDcmPullGetCallback(somi::net::Address dstAddress) : m_dstAddress(dstAddress)
{
    m_bitpreserving = false;
    m_nImagesReceived = 0;
}

void SomiDcmPullGetCallback::callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp)
{
    std::string temp_str;

    /* dump response number */
    _somiVLOG_INFO("Get Response %d :(%s)\n%s",
        responseCount,
        DU_cfindStatusString(rsp->DimseStatus),
        DIMSE_dumpMessage(temp_str, *rsp, DIMSE_INCOMING).c_str());

    if (rsp->DimseStatus != STATUS_Success && rsp->DimseStatus != STATUS_Pending && !DICOM_WARNING_STATUS(rsp->DimseStatus))
    {
        m_numFailedResponses++;
    }

    /* should we send a cancel back ?? */
    if (m_cancelled)
    {
        _somiVLOG_WARN("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
        OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
        if (cond.bad())
        {
            _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        }
    }
}

static void storeCallback(void* callbackData,
    T_DIMSE_StoreProgress* progress,
    T_DIMSE_C_StoreRQ* req,
    char* imageFileName,  // cppcheck-suppress constParameterCallback
    DcmDataset** imageDataSet,
    T_DIMSE_C_StoreRSP* rsp,
    DcmDataset** statusDetail)
{
    SomiQueryRetrieveStoreContext* context = OFstatic_cast(SomiQueryRetrieveStoreContext*, callbackData);
    context->callbackHandler(progress, req, imageFileName, imageDataSet, rsp, statusDetail);
}

void SomiDcmPullGetCallback::callbackData([[maybe_unused]] const char* pData, size_t nSize)
{
    _somiVLOG_INFO("callbackData %d bytes", (int) nSize);
}

void SomiDcmPullGetCallback::callbackSubOp(T_ASC_Association* assoc,
    T_ASC_PresentationContextID presID,
    T_DIMSE_C_StoreRQ* request,
    [[maybe_unused]] T_DIMSE_BlockingMode blockMode,
    [[maybe_unused]] int timeout)
{
    OFCondition cond = EC_Normal;
    std::string temp_str;
    OFCondition dbcond = EC_Normal;
    std::string imageFileName;
    std::unique_ptr<DcmFileFormat> dcmff = std::make_unique<DcmFileFormat>();
    DIC_AE callingTitle;
    DIC_AE calledTitle;
    DIC_AE respondingTitle;
    DIC_NODENAME callingHostName;
    DIC_NODENAME calledHostName;
    std::unique_ptr<DcmQueryRetrieveDatabaseHandle> dbHandle;
    int completeMode = -1;
    std::string storageName;

    if (!assoc || !assoc->params)
        return;

    if (!getAES()->getLocalAEManager()->findEntry(m_dstAddress,
            [&](const auto& index, const auto& entry)
            {
                storageName = entry.name;
                completeMode = entry.completeStudyMode;
            }))
    {
        _somiVLOG_ERR("No known local devices for [%s]", m_dstAddress.toString().c_str());
        return;
    }

    ASC_getAPTitles(assoc->params,
        callingTitle,
        sizeof(callingTitle),
        calledTitle,
        sizeof(calledTitle),
        respondingTitle,
        sizeof(respondingTitle));

    ASC_getPresentationAddresses(
        assoc->params, callingHostName, sizeof(callingHostName), calledHostName, sizeof(calledHostName));

    dbHandle = getStorageManager()->createDbHandler(storageName,
        somi::net::DicomSession(getLogChainId(),
            somi::net::Address(somi::net::Scheme::Type::any,
                somi::net::Host(callingHostName),
                somi::net::Port(),
                somi::net::Path(callingTitle)),
            m_dstAddress));

    if (!dbHandle)
    {
        _somiVLOG_ERR("Failed to get database handle for %s", m_dstAddress.toString().c_str());
        return;
    }

    // store SourceApplicationEntityTitle in metaheader
    if (*callingTitle)
        dcmff->getMetaInfo()->putAndInsertString(DCM_SourceApplicationEntityTitle, callingTitle);

    DcmDataset* dset = dcmff->getDataset();

    SomiQueryRetrieveStoreContext context(storageName, *dbHandle, std::move(dcmff), false, false, true, completeMode, NULL);

    chainLog(&context);

    _somiVLOG_INFO(
        "Received C-Store Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

    {
        somi::list params;
        params.Add("src_ae", callingTitle, true);
        params.Add("src_host", callingHostName, true);
        params.Add("dst", m_dstAddress.toString(), true);
        params.Add("dst_ae", m_dstAddress.path().toString(), true);
        params.Add("dst_addr", m_dstAddress.host().tcp_hostname(), true);
        params.Add("dst_port", m_dstAddress.port().tcp_port(), true);

        if (completeMode != -1)
            params.Add("complete_mode", completeMode, true);

        context.putImageParams(std::move(params));
    }

    if (!dcmIsaStorageSOPClassUID(request->AffectedSOPClassUID))
    {
        /* callback will send back sop class not supported status */
        context.setStatus(STATUS_STORE_Refused_SOPClassNotSupported);
        /* must still receive data */
        imageFileName = NULL_DEVICE_NAME;
    }
    else
    {
        dbcond = dbHandle->makeNewStoreFileName(request->AffectedSOPClassUID, request->AffectedSOPInstanceUID, imageFileName);
        if (dbcond.bad())
        {
            _somiLOG_ERR("storeSCP: Database: makeNewStoreFileName Failed");
            /* must still receive data */
            imageFileName = NULL_DEVICE_NAME;
            /* callback will send back out of resources status */
            context.setStatus(STATUS_STORE_Refused_OutOfResources);
        }
    }

#ifdef LOCK_IMAGE_FILES
    /* exclusively lock image file */
#ifdef O_BINARY
    int lockfd = ::open(imageFileName, (O_WRONLY | O_CREAT | O_TRUNC | O_BINARY), 0666);
#else
    int lockfd = ::open(imageFileName, (O_WRONLY | O_CREAT | O_TRUNC), 0666);
#endif
    if (lockfd < 0)
    {
        _somiVLOG_ERR("storeSCP: file locking failed, cannot create file %s", imageFileName.c_str());

        /* must still receive data */
        imageFileName = NULL_DEVICE_NAME;

        /* callback will send back out of resources status */
        context.setStatus(STATUS_STORE_Refused_OutOfResources);
    }
    else
        dcmtk_flock(lockfd, LOCK_EX);
#endif

    context.setFileName(imageFileName);


    /* we must still retrieve the data set even if some error has occured */

    if (m_bitpreserving) /* the bypass option can be set on the command line */
    {
        cond = DIMSE_storeProvider(assoc,
            presID,
            request,
            imageFileName.c_str(),
            true,
            NULL,
            storeCallback,
            reinterpret_cast<void*>(&context),
            DIMSE_NONBLOCKING,
            m_timeout);
    }
    else
    {
        cond = DIMSE_storeProvider(assoc,
            presID,
            request,
            reinterpret_cast<char*>(NULL),
            true,
            &dset,
            storeCallback,
            reinterpret_cast<void*>(&context),
            DIMSE_NONBLOCKING,
            m_timeout);
    }

    if (cond.bad())
    {
        _somiVLOG_ERR("Store SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());

        if (dset && dset->card())
        {
            dbHandle->logCorruptedData(NULL, dset);
        }
    }
    else
    {
        m_nImagesReceived += context.getNumNewImages();

        if (completeMode >= 0 && storageName.length())
        {
            for (const auto& uid : context.getStudiesUIDs())
            {
                getDataProcessor()->taskCompleteStudy(storageName, uid, "", completeMode);
            }
        }
    }

    if (cond.bad() || (context.getStatus() != STATUS_Success))
    {
        /* remove file */
        if (imageFileName != NULL_DEVICE_NAME)  // don't try to delete /dev/null
        {
            _somiVLOG_WARN("Store SCP: Deleting Image File: %s", imageFileName.c_str());
            unlink(imageFileName.c_str());
        }
        dbHandle->pruneInvalidRecords();
    }

#ifdef LOCK_IMAGE_FILES
    /* unlock image file */
    if (lockfd >= 0)
    {
        dcmtk_flock(lockfd, LOCK_UN);
        close(lockfd);
    }
#endif
}

// puller queue worker
SomiDicomStudyPullerRequestWorker::SomiDicomStudyPullerRequestWorker(
    uint64_t worker_id, std::unique_ptr<SomiDicomStudyPullerRequestParameters> params)
: somi::parallel::worker(worker_id)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMPRIORS_LOG)
, m_params(std::move(params))
{
    setLogChainId(m_params->getLogChainId());
}

SomiDicomStudyPullerRequestWorker::~SomiDicomStudyPullerRequestWorker(void)
{
}

void SomiDicomStudyPullerRequestWorker::run()
{
    const char* cgetTransferSyntaxes[] = { UID_JPEGProcess1TransferSyntax,
        UID_JPEGProcess2_4TransferSyntax,
        UID_JPEGProcess14SV1TransferSyntax,
        UID_JPEGLSLosslessTransferSyntax,
        UID_JPEGLSLossyTransferSyntax,
        UID_JPEG2000LosslessOnlyTransferSyntax,
        UID_JPEG2000TransferSyntax,
        UID_RLELosslessTransferSyntax };

    int num_cgetTransferSyntaxes = sizeof(cgetTransferSyntaxes) / sizeof(cgetTransferSyntaxes[0]);

    if (m_params)
    {
        std::unique_ptr<somi::dicom::scu> scu = m_params->getSCU();

        if (!scu)
        {
            _somiLOG_ERR("No SCU, exiting...");
            return;
        }

        // copy connection id from scu object, we need this for chained logging
        setLogChainId(scu->getLogChainId());

        chainLog(*scu);

        somi::net::DicomSession session(getLogChainId(), scu->getCallingAddress(), scu->getCalledAddress());

        scu->showPresentationContexts(true);

        OFCondition cond = scu->createAssociation();

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return;
        }

        std::unordered_map<std::string, std::unordered_map<std::string, int>> sops
            = { { UID_FINDStudyRootQueryRetrieveInformationModel,
                    { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } },
                  { UID_MOVEStudyRootQueryRetrieveInformationModel,
                      { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

        if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtMoveOnly)
        {
            sops[UID_GETStudyRootQueryRetrieveInformationModel]
                = { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } };
        }

        scu->createPresentationContexts(session, sops);
        sops.clear();

        if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtMoveOnly)
        {
            // okay now we need to add contexts for SCP role (for C-GET)
            if (m_params->getStudySOPClasses().size())
            {
                for (const auto& it_class : m_params->getStudySOPClasses())
                {
                    std::unordered_map<std::string, int> syntaxes;
                    for (int i = 0; i < num_cgetTransferSyntaxes; i++)
                    {
                        syntaxes[cgetTransferSyntaxes[i]] = 1;
                    }
                    sops[it_class.first] = syntaxes;
                }
                scu->createPresentationContexts(session, sops, ASC_SC_ROLE_SCP);
            }
            else
            {
                // add all supported sop classes
                for (int classIndex = 0; classIndex < numberOfDcmLongSCUStorageSOPClassUIDs; classIndex++)
                {
                    sops[std::string(dcmLongSCUStorageSOPClassUIDs[classIndex])] = {};
                }
                scu->createPresentationContexts(session, sops, ASC_SC_ROLE_SCP);
            }
        }

        // request association
        cond = scu->requestAssociation();
        if (cond.bad())
        {
            _somiVLOG_ERR("Can't request association: %s, %s", m_params->getName().c_str(), cond.text());
            return;
        }

        getPriorManager()->addRequestedStudy(m_params->getStudyUID());

        if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtMoveOnly)
        {
            // check if called ae accepted our SCP roles and try to C-GET study before we will request C-MOVE
            if (m_params->getStudySOPClasses().size() && scu->areSOPClassesAccepted(m_params->getStudySOPClasses()))
            {
                SomiDcmPullGetCallback callback(m_params->getDstAddress());

                scu->chainLog(&callback);

                cond = scu->getStudy(m_params->getStudyUID(), &callback);
                if (cond.bad())
                {
                    _somiVLOG_INFO("Failed to C-GET study %s to '%s': '%s', skip c-get method",
                        m_params->getStudyUID().c_str(),
                        m_params->getDstAddress().toString().c_str(),
                        cond.text());
                }
                else
                {
                    _somiVLOG_WARN("Successfull C-GET prior %s to '%s' (%d objects %d failed)",
                        m_params->getStudyUID().c_str(),
                        m_params->getDstAddress().toString().c_str(),
                        callback.getImagesReceived(),
                        callback.getNumFailedResponses());

                    getAES()->update_priorStudiesRequests(1);
                    return;
                }
            }
        }

        if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtGetOnly)
        {
            // okay, time to move it
            cond = scu->moveStudy(m_params->getStudyUID(), m_params->getDstAddress().path().toString());

            if (cond.bad())
            {
                _somiVLOG_ERR("Failed to C-MOVE prior %s from %s to '%s': '%s'",
                    m_params->getStudyUID().c_str(),
                    m_params->getSrcAddress().toString().c_str(),
                    m_params->getDstAddress().toString().c_str(),
                    cond.text());
                return;
            }
            else
            {
                _somiVLOG_WARN("Successfull C-MOVE prior %s from %s to '%s'",
                    m_params->getStudyUID().c_str(),
                    m_params->getSrcAddress().toString().c_str(),
                    m_params->getDstAddress().toString().c_str());

                getAES()->update_priorStudiesRequests(1);
            }
        }
    }
    else
        _somiLOG_ERR("Empty parameters, exiting...");
}

// puller queue manager
SomiDicomStudyPullerRequestManager::SomiDicomStudyPullerRequestManager(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMPRIORS_LOG)
{
    m_time_check_slow_workers = 0;
}

SomiDicomStudyPullerRequestManager::~SomiDicomStudyPullerRequestManager(void)
{
}

void SomiDicomStudyPullerRequestManager::workBegin()
{
    somi::parallel::activemanager::workBegin();
}

void SomiDicomStudyPullerRequestManager::manage()
{
    somi::parallel::activemanager::manage();

    uint64_t uptime = getUpTimeSeconds();

    if (uptime > m_time_check_slow_workers)
    {
        int num_slow_workers = getNumSlowWorkers(DICOM_PULLER_WORKER_TIME_LIMIT);
        if (num_slow_workers > 0)
        {
            _somiVLOG_WARN("%d of %d pullers is running > %d secs!",
                num_slow_workers,
                (int) numActiveWorkers(),
                DICOM_PULLER_WORKER_TIME_LIMIT);
        }
        m_time_check_slow_workers = uptime + DICOM_PULLER_WORKER_TIME_LIMIT + 10;
    }
}

std::unique_ptr<somi::worker> SomiDicomStudyPullerRequestManager::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    if (m_tasks.size())
    {
        std::unique_ptr<SomiDicomStudyPullerRequestWorker> worker
            = std::make_unique<SomiDicomStudyPullerRequestWorker>(worker_id, std::move(m_tasks.front()));
        if (worker == nullptr)
        {
            _somiLOG_ERR("Memory exhausted");
            return nullptr;
        }
        chainLog(*worker);
        m_tasks.pop_front();
        return worker;
    }
    return nullptr;
}

void SomiDicomStudyPullerRequestManager::workDone()
{
    _somiLOG_WARN("Stopping dicom puller request manager");
    somi::parallel::activemanager::workDone();
}

bool SomiDicomStudyPullerRequestManager::pullStudy(const std::string& studyUID,
    std::unordered_map<std::string, int> sopClasses,
    uint64_t cid,
    somi::net::Address callingAddress,
    somi::net::Address dstAddress,
    somi::net::Address srcAddress,
    somi::props::PriorEntry::ReqType reqType)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(cid));

    SomiDicomStudyPullerRequestParameters* params
        = new SomiDicomStudyPullerRequestParameters(studyUID, sopClasses, callingAddress, dstAddress, srcAddress, reqType);

    _somiVLLOG_WARN(cid_log, "Pull request: %s", params->getName().c_str());

    params->setLogChainId(cid);
    chainLog(params);

    {
        auto locker = acquireManagerWriteLock();
        m_tasks.emplace_back(params);
    }

    wakeUpManager();

    return true;
}
