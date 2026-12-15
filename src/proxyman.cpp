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

#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>
#include <somi/error.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>
#include <somi/proxies.h>
#include <somi/proxyman.h>
#include <somi/dsi.h>
#include <somi/logfactory.h>
#include <somi/dataobj.h>
#include <somi/data/keyvalues.h>
#include <somi/utils/strutil.h>
#include <somi/process.h>
#include <somi/storages.h>
#include <somi/localaes.h>
#include <somi/qrcbs.h> /* for class deQueryRetrieveStoreContext */
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcompat.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <somi/dcmqrdba.h>
#include <somi/global_logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/index.h>
#include <somi/utils/list.h>
#include <somi/worker.h>
#include <memory>
#include <chrono>
#include <functional>
#include <initializer_list>
#include <list>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std::literals;

SomiCMoveSynchronizedCallbackPostBox::SomiCMoveSynchronizedCallbackPostBox() : m_theSemaphore(1)
{
    m_cancelled = false;
    m_finished = false;
    m_box.create();
}

bool SomiCMoveSynchronizedCallbackPostBox::getNextObject(unsigned int timeout_sec,
    somi::net::DicomSession& objectSession,
    std::string& SOPClassUID,
    std::string& TransferSyntax,
    std::string& SOPInstanceUID,
    std::string& fileName,
    bool& removeFile,
    unsigned int& remaining)
{
    somi::dsi::node* box = NULL;
    uint32_t num = 0;

    m_theMutex.lock();
    box = m_box.findSubStr("box");
    if (box)
    {
        num = box->get_num_strs();
    }
    m_theMutex.unlock();

    bool signaled = false;

    while (num == 0 && !finished() && timeout_sec > 0)
    {
        if (m_theSemaphore.try_acquire_for(std::chrono::milliseconds(1000)))
            signaled = true;

        if (signaled || m_cancelled)
            break;
        timeout_sec--;
    }

    if (m_cancelled)
        return false;

    std::unique_lock lock(m_theMutex);

    box = m_box.findSubStr("box");

    if (!box)
    {
        return false;
    }

    num = box->get_num_strs();
    if (!num)
        return false;

    somi::dsi::str_item* obj = box->get_str(0);

    const somi::dsi::node* object = itemToNode(obj);
    if (!object)
        return false;

    std::string_view object_name = box->get_str_name(obj);

    SOPClassUID = object->findString("sop"sv, "");
    TransferSyntax = object->findString("xfr"sv, "");
    SOPInstanceUID = object->findString("objectUID"sv, "");
    fileName = object->findString("fileName"sv, "");
    removeFile = object->findString("removeFile"sv, "false") == "true";

    objectSession = somi::net::DicomSession(object->findu64("cid"sv, 0),
        somi::net::Address(object->findString("caller"sv)),
        somi::net::Address(object->findString("callee"sv, "")));

    box->remove(object_name);

    if (!finished())
    {
        // lets be optimistic
        remaining = num + 1;
    }
    else
    {
        remaining = num;
    }

    return true;
}

void SomiCMoveSynchronizedCallbackPostBox::addObject(const somi::net::DicomSession& session,
    const std::string& SOPClassUID,
    const std::string& TransferSyntax,
    const std::string& SOPInstanceUID,
    const std::string& fileName,
    bool removeFile)
{
    std::unique_lock lock(m_theMutex);

    somi::dsi::node* box = m_box.findSubStr("box");

    if (!box)
    {
        box = m_box.setMap("box", true, true, 16);
    }

    somi::dsi::node* object = box->setMap(fileName, true, 16, 256, 512);

    object->add("sop", SOPClassUID);
    object->add("xfr", TransferSyntax);
    object->add("objectUID", SOPInstanceUID);
    object->add("fileName", fileName);
    object->add("removeFile", removeFile ? "true" : "false");
    object->add64("cid", session.cid());
    object->add("caller", session.callingAddress().toString());
    object->add("callee", session.calledAddress().toString());

    lock.unlock();

    m_theSemaphore.release();
}

class SomiDcmProxyFindSCUCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    SomiDcmProxyFindSCUCallback(int cancelAfterNResponses)
    {
        cancelAfterNResponses_ = cancelAfterNResponses;
    }

    void callback(
        T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers) override
    {
        /* dump delimiter */
        _somiLOG_INFO("---------------------------");

        /* dump response number */
        _somiVLOG_WARN("Find Response: %d (%s)", responseCount, DU_cfindStatusString(rsp->DimseStatus));


        if (responseIdentifiers)
        {
            /* dump data set which was received */
            std::ostringstream stream;
            stream << DcmObject::PrintHelper(*responseIdentifiers);
            _somiLOG_WARN(stream.str());

            result.emplace_back(new DcmDataset(*responseIdentifiers));
        }

        /* should we send a cancel back ??, for DICOM instances only*/
        if (assoc_ != nullptr && cancelAfterNResponses_ == responseCount)
        {
            _somiVLOG_INFO("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
            OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            }
        }
    }

    void takeResult(std::vector<std::unique_ptr<somi::data::object>>& list, const somi::net::DicomSession& session)
    {
        _somiVLOG_DEBUG("Gave %u records to parent", static_cast<unsigned int>(result.size()));
        for (size_t i = 0; i < result.size(); i++)
        {
            somi::data::object* mo = new somi::data::object(result[i].release(), nullptr, nullptr, true);
            mo->setNetworkParams(session);

            list.emplace_back(mo);
        }
        result.clear();
    }

private:
    /// if non-negative, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
    int cancelAfterNResponses_;

    std::vector<std::unique_ptr<DcmDataset>> result;
};

class SomiDcmProxyMoveSCUCallback : public SomiDcmMoveSCUCallback, public SomiLogger
{
public:
    SomiDcmProxyMoveSCUCallback() : SomiDcmMoveSCUCallback()
    {
        m_numFailedResponses = 0;
    }

    void callback([[maybe_unused]] T_DIMSE_C_MoveRQ* request, int responseCount, T_DIMSE_C_MoveRSP* rsp) override
    {
        if (infoLevelVerbosity())
        {
            std::string temp_str;
            /* dump response number */
            _somiVLOG_INFO("Move Response %d :(%s)\n%s",
                responseCount,
                DU_cfindStatusString(rsp->DimseStatus),
                DIMSE_dumpMessage(temp_str, *rsp, DIMSE_INCOMING).c_str());
        }

        if (rsp->DimseStatus != STATUS_Success && rsp->DimseStatus != STATUS_Pending && !DICOM_WARNING_STATUS(rsp->DimseStatus))
        {
            m_numFailedResponses++;
        }
    }

    void callbackSubOp([[maybe_unused]] T_ASC_Network* aNet, [[maybe_unused]] T_ASC_Association** subAssoc) override
    {
        _somiLOG_INFO("Move SubOp request");
    }
};

// c-get pull callback
class SomiDcmProxyGetCallback : public SomiDcmGetSCUCallback, public SomiLogger
{
public:
    /** constructor
     *  @param extractResponsesToFile if true, C-GET-RSP datasets will be stored as DICOM files
     *  @param cancelAfterNResponses if non-negative, a C-GET-CANCEL will be issued after the
     *    given number of incoming C-GET-RSP messages
     */
    SomiDcmProxyGetCallback(DIC_US moveMsgID,
        const std::string& moveOrigAE,
        somi::net::Address srcAddress,
        somi::net::Address dstAddress,
        volatile bool* ext_cancelled);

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
    volatile bool* m_ext_cancelled;
    bool m_bitpreserving;
    int m_nImagesReceived;

    DIC_US m_moveMsgID;
    std::string m_moveOrigAE;

    somi::net::Address m_srcAddress;

    somi::net::Address m_dstAddress;
};

SomiDcmProxyGetCallback::SomiDcmProxyGetCallback(DIC_US moveMsgID,
    const std::string& moveOrigAE,
    somi::net::Address srcAddress,
    somi::net::Address dstAddress,
    volatile bool* ext_cancelled)
: m_ext_cancelled(ext_cancelled)
, m_bitpreserving(false)
, m_nImagesReceived(0)
, m_moveMsgID(moveMsgID)
, m_moveOrigAE(moveOrigAE)
, m_srcAddress(srcAddress)
, m_dstAddress(dstAddress)
{
}

void SomiDcmProxyGetCallback::callbackData([[maybe_unused]] const char* pData, size_t nSize)
{
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("callbackData %u bytes", static_cast<unsigned int>(nSize));
    }
}

void SomiDcmProxyGetCallback::callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp)
{
    std::string temp_str;

    if (infoLevelVerbosity())
    {
        /* dump response number */
        _somiVLOG_INFO("Get Response %d :(%s)\n%s",
            responseCount,
            DU_cfindStatusString(rsp->DimseStatus),
            DIMSE_dumpMessage(temp_str, *rsp, DIMSE_INCOMING).c_str());
    }

    if (rsp->DimseStatus != STATUS_Success && rsp->DimseStatus != STATUS_Pending && !DICOM_WARNING_STATUS(rsp->DimseStatus))
    {
        m_numFailedResponses++;
    }

    /* should we send a cancel back ?? */
    if (m_cancelled || (m_ext_cancelled && *m_ext_cancelled))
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

void SomiDcmProxyGetCallback::callbackSubOp(T_ASC_Association* assoc,
    T_ASC_PresentationContextID presID,
    T_DIMSE_C_StoreRQ* request,
    [[maybe_unused]] T_DIMSE_BlockingMode blockMode,
    [[maybe_unused]] int timeout)
{
    std::string imageFileName;
    std::unique_ptr<DcmFileFormat> dcmff = std::make_unique<DcmFileFormat>();
    somi::list params;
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
            [&]([[maybe_unused]] const auto& entry_index, const auto& entry)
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

    dbHandle = getStorageManager()->createDbHandler(
        storageName, somi::net::DicomSession(getLogChainId(), m_srcAddress, m_dstAddress));

    if (!dbHandle)
    {
        _somiVLOG_ERR("Failed to get database handle for %s", m_dstAddress.toString().c_str());
        return;
    }

    // store SourceApplicationEntityTitle in metaheader
    dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_SourceApplicationEntityTitle, m_srcAddress.path().toString());

    bool isNewImage = false, isNewStudy = false;
    std::string objDescription, studyUID;

    // заказываем приём данных в уже подготовленный для этого контейнер!
    DcmDataset* dataSet = dcmff->getDataset();

    // лямбда сохранения полученных данных
    SomiQueryRetrieveStoreContext::DataHandler saver
        = [this, request, &dbHandle, &dcmff, &params, &isNewImage, &isNewStudy, &objDescription, &studyUID](
              uint64_t transferBeginTime,
              uint64_t transferEndTime,
              uint64_t dataSize,
              DcmDataset** dataSet_,
              DcmQueryRetrieveDatabaseStatus& dbStatus) -> OFCondition
    {
        if (!dataSet_ || !*dataSet_ || !dbHandle)
            return EC_IllegalParameter;

        params.Add64("t1", transferBeginTime);
        params.Add64("t2", transferEndTime);
        params.Add64("s1", dataSize);

        OFCondition cond = dbHandle->storeRequest(request->AffectedSOPClassUID,
            request->AffectedSOPInstanceUID,
            std::move(dcmff),
            dataSize,
            params,
            isNewImage,
            isNewStudy,
            studyUID,
            objDescription);

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("storeSCP: Database: storeRequest Failed (%s): %s",
                DU_cstoreStatusString(dbStatus.status()),
                DimseCondition::dump(temp_str, cond).c_str());
            dbStatus.putErrorComments(cond.text());
            dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
            return cond;
        }

        return cond;
    };

    std::string temp_str;
    SomiQueryRetrieveStoreContext context(saver, false, false, true);
    chainLog(&context);

    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO(
            "Received C-Store Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());
    }

    params.Add("caller", m_srcAddress.toString(), true);
    params.Add("callee", m_dstAddress.toString(), true);

    if (completeMode != -1)
        params.Add("complete_mode", completeMode, true);

    if (m_moveMsgID > 0)
    {
        params.Add("mo_id", m_moveMsgID);
    }

    if (m_moveOrigAE.length())
    {
        params.Add("mo_ae", m_moveOrigAE);
    }

    if (getLogChainId() > 0)
    {
        params.Add64("cid", getLogChainId());
    }

    if (!dcmIsaStorageSOPClassUID(request->AffectedSOPClassUID))
    {
        /* callback will send back sop class not supported status */
        context.setStatus(STATUS_STORE_Refused_SOPClassNotSupported);
        /* must still receive data */
        imageFileName = NULL_DEVICE_NAME;
    }

    /* we must still retrieve the data set even if some error has occured */
    OFCondition cond = DIMSE_storeProvider(assoc,
        presID,
        request,
        imageFileName.empty() ? nullptr : imageFileName.c_str(),
        OFTrue,
        imageFileName.empty() ? &dataSet : nullptr,
        storeCallback,
        reinterpret_cast<void*>(&context),
        DIMSE_NONBLOCKING,
        m_timeout);

    if (cond.good())
    {
        m_nImagesReceived++;

        if (completeMode >= 0 && !storageName.empty() && !studyUID.empty())
        {
            getDataProcessor()->taskCompleteStudy(storageName, studyUID, "", completeMode);
        }
    }
    else
    {
        _somiVLOG_ERR("Store SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        if (dcmff && dcmff->getDataset() && dcmff->getDataset()->card())
        {
            dbHandle->logCorruptedData(NULL, dcmff->getDataset());
        }
    }
}

// small proxy helper
class SomiProxyRequest : public SomiLogger
{
public:
    SomiProxyRequest()
    {
        m_cancelled = false;
    };

    OFCondition commitment_report(const somi::net::DicomSession& session,
        const T_DIMSE_N_EventReportRQ& rq,
        const DcmDataset& rqData,
        const somi::list& parameters)
    {
        _somiLOG_WARN("Start N-REPORT-RQ commitment proxy");

        somi::net::DicomSession orig_session = somi::net::DicomSession(parameters.Findu64("cid"sv, 0),
            somi::net::Address(parameters.Find("src_address"sv, "")),
            somi::net::Address(parameters.Find("local_address"sv, "")));

        somi::net::Address myAddress(
            somi::net::Scheme::Type::any, somi::net::Host(), somi::net::Port(), somi::net::Path(orig_session.calledAE()));

        somi::net::Address aeRemoteAddress;
        SomiAeRemoteManager::index_type aeRemoteIndex;

        if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                orig_session.callingAddress(),
                [&aeRemoteAddress, &aeRemoteIndex](const auto& index, const auto& entry)
                {
                    aeRemoteAddress = entry.address;
                    aeRemoteIndex = index;
                }))
        {
            if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kAnySchemaSameAE,
                    orig_session.callingAddress(),
                    [&aeRemoteAddress, &aeRemoteIndex](const auto& index, const auto& entry)
                    {
                        aeRemoteAddress = entry.address;
                        aeRemoteIndex = index;
                    }))
            {
                _somiVLOG_ERR("Unable to get remote device record by AE=%s (host %s)",
                    orig_session.callingAE().c_str(),
                    orig_session.callingHost().c_str());

                return EC_IllegalParameter;
            }
        }

        std::unique_ptr<somi::dicom::scu> scu;

        OFCondition cond = getAES()->getRemoteAEManager()->openSCU(myAddress, aeRemoteIndex, scu, 0);

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return cond;
        }

        _somiVLOG_WARN("COMMITMENT proxy result forwarder from %s to %s",
            myAddress.toString().c_str(),
            aeRemoteAddress.toString().c_str());

        _somiLOG_INFO("COMMITMENT proxy Sub-SCU is initialized");

        chainLog(*scu);

        scu->showPresentationContexts(true);

        cond = scu->createAssociation();

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return cond;
        }
        else
        {
            std::unordered_map<std::string, std::unordered_map<std::string, int>> sops
                = { { UID_StorageCommitmentPushModelSOPClass,
                    { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

            scu->createPresentationContexts(session, sops);

            // request association
            cond = scu->requestAssociation();
            if (cond.bad())
            {
                _somiVLOG_ERR("COMMITMENT PROXY: Can't request association: [%s->%s], %s",
                    scu->getCallingAddress().toString().c_str(),
                    scu->getCalledAddress().toString().c_str(),
                    cond.text());
                return cond;
            }

            DcmDataset resultDataset(rqData);

            std::string origTransactionUid{ parameters.Find("transaction_uid"sv) }, requestTransactionUid;

            resultDataset.findAndGetOFStringArray(DCM_TransactionUID, requestTransactionUid);

            _somiVLOG_INFO(
                "Restore Transaction UID from '%s' to '%s'", requestTransactionUid.c_str(), origTransactionUid.c_str());

            resultDataset.putAndInsertOFStringArray(DCM_TransactionUID, origTransactionUid);

            unsigned int DimseStatus;

            cond = scu->nreportSCU(UID_StorageCommitmentPushModelSOPClass,
                UID_StorageCommitmentPushModelSOPInstance,
                rq.EventTypeID,
                &resultDataset,
                DimseStatus);

            if (cond.good()) {}
        }

        return EC_Normal;
    }

    OFCondition commitment(const SomiProxyManager::index_type& rule_index,
        const somi::net::DicomSession& session,
        const T_DIMSE_N_ActionRQ& rq,
        const DcmDataset& rqData,
        DcmDataset& result)
    {
        std::vector<somi::net::Address> proxyTargetAddress;
        std::string entryName;

        if (!getProxyManager()->getEntry(rule_index,
                [&proxyTargetAddress, &entryName](const auto& index, const auto& entry)
                {
                    proxyTargetAddress = entry.targetAddress;
                    entryName = SomiProxyManager::entryName(index, entry);
                }))
        {
            _somiVLOG_ERR("Failed to get proxy rule by index %lu", static_cast<unsigned long>(rule_index));
            return EC_IllegalParameter;
        }

        OFCondition cond = EC_Normal;

        _somiVLOG_WARN("Start N-ACTION commitment proxy, [%s]", entryName.c_str());

        // we will send request to the first target only
        if (!proxyTargetAddress.size())
        {
            _somiVLOG_ERR("Wrong proxy rule %s target address", entryName.c_str());

            return EC_InvalidValue;
        }

        auto address = proxyTargetAddress[0];

        SomiAeRemoteManager::index_type aeRemoteIndex;
        somi::net::Address aeRemoteAddress;
        std::string aeRemoteLocalAE;
        std::string aeRemoteLocalAddr;

        if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                address,
                [&aeRemoteIndex, &aeRemoteAddress, &aeRemoteLocalAE, &aeRemoteLocalAddr](const auto& index, const auto& entry)
                {
                    aeRemoteIndex = index;
                    aeRemoteAddress = entry.address;
                    aeRemoteLocalAE = entry.localAe;
                    aeRemoteLocalAddr = entry.localAddr;
                }))
        {
            _somiVLOG_ERR("Unable to get remote device record by address=%s", address.toString().c_str());
            return EC_IllegalParameter;
        }

        std::unique_ptr<somi::data::object> request = std::make_unique<somi::data::object>(rqData);

        // support promiscuous mode
        if (aeRemoteLocalAE.length())
        {
            if (aeRemoteLocalAE == "*")
            {
                request->setNetworkParams().callingAE(session.callingAE());
            }
            else
            {
                request->setNetworkParams().callingAE(aeRemoteLocalAE);
            }
        }
        else
        {
            request->setNetworkParams().callingAE(session.calledAE());
        }

        request->setNetworkParams().callingHost("");

        if (aeRemoteLocalAddr.length())
        {
            // * or +
            if (aeRemoteLocalAddr.length() == 1)
            {
                // not sure how this will work, disable for now
                // nreq.setNetworkParams().callingHost(session.calledHost());
            }
            else
            {
                // use binding address from the remote settings
                request->setNetworkParams().callingHost(aeRemoteLocalAddr);
            }
        }

        std::unique_ptr<somi::dicom::scu> scu;

        _somiVLOG_WARN("COMMITMENT proxy data collector retrieving data from %s using SCU %s",
            aeRemoteAddress.toString().c_str(),
            request->getNetworkParams().callingAddress().toString().c_str());

        cond = getAES()->getRemoteAEManager()->openSCU(request->getNetworkParams().callingAddress(), aeRemoteIndex, scu, 0);
        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return EC_IllegalParameter;
        }

        _somiLOG_INFO("COMMITMENT proxy Sub-SCU is initialized");

        scu->showPresentationContexts(true);

        cond = scu->createAssociation();

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return cond;
        }
        else
        {
            std::unordered_map<std::string, std::unordered_map<std::string, int>> sops = { { rq.RequestedSOPClassUID,
                { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

            scu->createPresentationContexts(session, sops);

            // request association
            cond = scu->requestAssociation();
            if (cond.bad())
            {
                _somiVLOG_ERR("COMMITMENT PROXY: Can't request association: [%s->%s], %s",
                    scu->getCallingAddress().toString().c_str(),
                    scu->getCalledAddress().toString().c_str(),
                    cond.text());
                return cond;
            }

            bool asyncMode = false;
            DcmDataset* rqDataset = request->getDset();

            char tuid[128];
            std::string proxyTransactionUid = dcmGenerateUniqueIdentifier(tuid), origTransactionUid;

            rqDataset->findAndGetOFStringArray(DCM_TransactionUID, origTransactionUid);

            _somiVLOG_INFO("Change Transaction UID from '%s' to '%s'", origTransactionUid.c_str(), proxyTransactionUid.c_str());

            rqDataset->putAndInsertOFStringArray(DCM_TransactionUID, proxyTransactionUid);

            {
                somi::list transactionParams;

                transactionParams.Add("action"sv, "proxy-commitment-scu"sv, true);
                transactionParams.Add("transaction_uid"sv, origTransactionUid, true);
                transactionParams.Add64("cid"sv, session.cid(), true);
                transactionParams.Add("src_address"sv, session.callingAddress().toString(), true);
                transactionParams.Add("local_address"sv, session.calledAddress().toString(), true);
                transactionParams.Add64("time"sv, time(0), true);

                // keep transaction in cache for the next XX hours, it will wait for N-REPORT-RQ
                _somiVLOG_WARN("Store N-Action commitment request (%s:%s) parameters in the cache",
                    origTransactionUid.c_str(),
                    proxyTransactionUid.c_str());
                somi::data::getKeyValues()->setValue(proxyTransactionUid, 2 * 60 * 60, transactionParams.ToString());
            }

            cond = scu->commitSCU(
                asyncMode,
                rqDataset,
                []([[maybe_unused]] const T_DIMSE_N_ActionRSP& rsp,
                    [[maybe_unused]] const DcmDataset* dset,
                    [[maybe_unused]] const DcmDataset* statusDetail) {},
                [&result]([[maybe_unused]] const T_DIMSE_N_EventReportRQ& _rq,
                    const DcmDataset* dset,
                    [[maybe_unused]] const DcmDataset* statusDetail)
                {
                    if (dset)
                    {
                        result = *dset;
                    }
                });

            if (cond.good())
            {
                // switch transaction uid back to original one
                result.putAndInsertOFStringArray(DCM_TransactionUID, origTransactionUid);
            }
            else
            {
                if (cond == EC_WaitingForCommitmentData)
                {
                    // just nothing for now
                }
            }
        }

        _somiLOG_WARN("COMMITMENT proxy data collector is finished");

        getAES()->update_proxyCommitmentRequests(1);

        return cond;
    }

    OFCondition cfind(const SomiProxyManager::index_type& rule_index,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req,
        std::vector<std::unique_ptr<somi::data::object>>& res,
        bool allowFixRetrieveAETitle,
        bool findRetrieveAE)
    {
        std::vector<somi::net::Address> proxyTargetAddress;
        bool proxyFixRetAEOnFind;
        std::string entryName;

        if (!getProxyManager()->getEntry(rule_index,
                [&proxyTargetAddress, &entryName, &proxyFixRetAEOnFind](const auto& index, const auto& entry)
                {
                    proxyTargetAddress = entry.targetAddress;
                    proxyFixRetAEOnFind = entry.fixRetAeOnfind;
                    entryName = SomiProxyManager::entryName(index, entry);
                }))
        {
            _somiVLOG_ERR("Failed to get proxy rule by index %lu", static_cast<unsigned long>(rule_index));
            return EC_IllegalParameter;
        }

        _somiVLOG_WARN("Start C-FIND proxy data collector, [%s], priority %d", entryName.c_str(), priority);

        // create temporary storage for united c-find results
        std::vector<std::unique_ptr<somi::data::object>> moIns;

        for (size_t idx = 0; idx < proxyTargetAddress.size(); idx++)
        {
            auto address = proxyTargetAddress[idx];

            SomiAeRemoteManager::index_type aeRemoteIndex;
            somi::net::Address aeRemoteAddress;
            std::string aeRemoteLocalAE;
            std::string aeRemoteLocalAddr;

            if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                    address,
                    [&aeRemoteIndex, &aeRemoteAddress, &aeRemoteLocalAE, &aeRemoteLocalAddr](
                        const auto& index, const auto& entry)
                    {
                        aeRemoteIndex = index;
                        aeRemoteAddress = entry.address;
                        aeRemoteLocalAE = entry.localAe;
                        aeRemoteLocalAddr = entry.localAddr;
                    }))
            {
                _somiVLOG_ERR("Unable to get remote device record by idx=%u, address=%s",
                    static_cast<unsigned int>(idx),
                    address.toString().c_str());
                continue;
            }

            std::unique_ptr<somi::data::object> request = std::make_unique<somi::data::object>(req);

            // support promiscuous mode
            if (aeRemoteLocalAE.length())
            {
                if (aeRemoteLocalAE == "*")
                {
                    request->setNetworkParams().callingAE(session.callingAE());
                }
                else
                {
                    request->setNetworkParams().callingAE(aeRemoteLocalAE);
                }
            }
            else
            {
                request->setNetworkParams().callingAE(session.calledAE());
            }

            request->setNetworkParams().callingHost("");

            if (aeRemoteLocalAddr.length())
            {
                // * or +
                if (aeRemoteLocalAddr.length() == 1)
                {
                    // not sure how this will work, disable for now
                    // nreq.setNetworkParams().callingHost(session.calledHost());
                }
                else
                {
                    // use binding address from the remote settings
                    request->setNetworkParams().callingHost(aeRemoteLocalAddr);
                }
            }

            if (request->getDset() == nullptr)
            {
                _somiVLOG_ERR("Skipping invalid request dataset [%s->%s]!",
                    request->setNetworkParams().callingAddress().toString().c_str(),
                    aeRemoteAddress.toString().c_str());

                continue;
            }

            _somiVLOG_WARN("C-FIND proxy data collector retrieving data from %s using SCU %s",
                aeRemoteAddress.toString().c_str(),
                request->getNetworkParams().callingAddress().toString().c_str());

            std::unique_ptr<somi::dicom::scu> scu;

            OFCondition cond
                = getAES()->getRemoteAEManager()->openSCU(request->getNetworkParams().callingAddress(), aeRemoteIndex, scu, 0);

            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                return EC_IllegalParameter;
            }
            // copy connection id from scu object, we need this for chained logging
            // setLogChainId(pscu->getLogChainId());

            _somiLOG_INFO("C-FIND proxy Sub-SCU is initialized");

            chainLog(*scu);

            scu->showPresentationContexts(true);

            cond = scu->createAssociation();

            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                return cond;
            }

            std::unordered_map<std::string, std::unordered_map<std::string, int>> sops
                = { { SOPClassUID, { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

            scu->createPresentationContexts(session, sops);

            // request association
            cond = scu->requestAssociation();
            if (cond.bad())
            {
                _somiVLOG_ERR("CFIND PROXY: Can't request association: [%s->%s], %s",
                    scu->getCallingAddress().toString().c_str(),
                    scu->getCalledAddress().toString().c_str(),
                    cond.text());
                return cond;
            }

            SomiDcmProxyFindSCUCallback cbfindCallback(0);

            chainLog(&cbfindCallback);

            cond = scu->findSCU(*(request->getDset()), SOPClassUID.c_str(), priority, 0, NULL, &cbfindCallback);
            if (cond.good())
            {
                somi::net::DicomSession takeSession;

                takeSession.cid(scu->getLogChainId());
                takeSession.callingAE(scu->getCallingAddress().path().toString());
                takeSession.callingHost(scu->getCallingAddress().host().tcp_hostname());
                takeSession.calledAE(scu->getCalledAddress().path().toString());
                takeSession.calledHost(scu->getCalledAddress().host().tcp_hostname());
                takeSession.calledPort(scu->getCalledAddress().port().tcp_port());
                takeSession.destAE(scu->getCalledAddress().path().toString());
                takeSession.destHost(scu->getCalledAddress().host().tcp_hostname());
                takeSession.destPort(scu->getCalledAddress().port().tcp_port());

                cbfindCallback.takeResult(moIns, takeSession);
                _somiVLOG_WARN("CFIND PROXY: Received %u records from [%s->%s], %s",
                    static_cast<unsigned int>(moIns.size()),
                    scu->getCallingAddress().toString().c_str(),
                    scu->getCalledAddress().toString().c_str(),
                    cond.text());


                if (findRetrieveAE)
                {
                    std::string strFoundRetrieveAE;

                    for (const auto& pitem : moIns)
                    {
                        if (pitem && pitem->getDset())
                        {
                            pitem->getDset()->findAndGetOFString(DCM_RetrieveAETitle, strFoundRetrieveAE);
                            strFoundRetrieveAE = somi::strutil::trim(strFoundRetrieveAE);
                        }
                        if (strFoundRetrieveAE.length())
                        {
                            break;
                        }
                    }
                    if (strFoundRetrieveAE.length())
                    {
                        _somiVLOG_WARN("CFIND PROXY: Stop polling we have found retrieve AE = %s", strFoundRetrieveAE.c_str());
                        break;
                    }
                }
            }
            else
            {
                return cond;
            }
        }

        // fix RetrieveAETitle if required
        if (allowFixRetrieveAETitle && proxyFixRetAEOnFind)
        {
            for (const auto& pitem : moIns)
            {
                if (pitem && pitem->getDset())
                {
                    std::string retrieveAETitle;

                    pitem->getDset()->findAndGetOFString(DCM_RetrieveAETitle, retrieveAETitle);

                    // todo: validate current RetrieveAETitle ?

                    retrieveAETitle = session.calledAE();
                    pitem->getDset()->putAndInsertOFStringArray(DCM_RetrieveAETitle, retrieveAETitle);
                }
            }
        }

        // перемещаем результат в переменную вызывающего
        res = std::move(moIns);
        if (res.size())
        {
            // sort results according to the local device settings ?
        }

        _somiVLOG_WARN(
            "C-FIND proxy data collector is finished, %u records will be returned", static_cast<unsigned int>(res.size()));

        getAES()->update_proxyCFindRequests(1);

        return EC_Normal;
    }

    OFCondition cmove(const SomiProxyManager::index_type& rule_index,
        [[maybe_unused]] std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
        DIC_US moveMsgID,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req,
        bool allowCGet)
    {
        std::vector<somi::net::Address> proxyTargetAddress;
        somi::net::Address proxyMyAddress;
        bool proxyFindRetAEOnMove;
        std::string entryName;

        if (!getProxyManager()->getEntry(rule_index,
                [&proxyTargetAddress, &entryName, &proxyFindRetAEOnMove, &proxyMyAddress](const auto& index, const auto& entry)
                {
                    proxyTargetAddress = entry.targetAddress;
                    proxyFindRetAEOnMove = entry.findRetAeOnmove;
                    proxyMyAddress = entry.myAddress;
                    entryName = SomiProxyManager::entryName(index, entry);
                }))
        {
            _somiVLOG_ERR("Failed to get proxy rule by index %u", static_cast<unsigned int>(rule_index));
            return EC_IllegalParameter;
        }

        _somiVLOG_WARN("Start C-MOVE proxy data requestor, [%s], Move MSG ID: %u, priority %d",
            entryName.c_str(),
            static_cast<unsigned int>(moveMsgID),
            priority);

        std::string retrieveAETitle;
        somi::net::DicomSession retrieveSession;

        if (proxyFindRetAEOnMove)
        {
            // TODO: not necessary for C-GET proxy

            _somiLOG_INFO("Find out list of possible \"Retrieve AE Title\" using C-Find pre-requests");
            std::string pre_req_sop_class;
            std::vector<std::unique_ptr<somi::data::object>> pre_req_result;

            if (SOPClassUID == UID_MOVEPatientRootQueryRetrieveInformationModel
                || SOPClassUID == UID_GETPatientRootQueryRetrieveInformationModel)
            {
                pre_req_sop_class = UID_FINDPatientRootQueryRetrieveInformationModel;
            }
            else if (SOPClassUID == UID_MOVEStudyRootQueryRetrieveInformationModel
                || SOPClassUID == UID_GETStudyRootQueryRetrieveInformationModel)
            {
                pre_req_sop_class = UID_FINDStudyRootQueryRetrieveInformationModel;
            }
            else if (SOPClassUID == UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel
                || SOPClassUID == UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel)
            {
                pre_req_sop_class = UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel;
            }
            else
            {
                pre_req_sop_class = SOPClassUID;
            }

            cfind(rule_index, pre_req_sop_class, priority, session, req, pre_req_result, false, true);
            for (size_t i = 0; i < pre_req_result.size(); i++)
            {
                DcmDataset* d = pre_req_result[i]->getDset();
                if (d)
                {
                    if (!retrieveAETitle.length())
                    {
                        d->findAndGetOFString(DCM_RetrieveAETitle, retrieveAETitle);
                        if (retrieveAETitle.length())
                        {
                            retrieveSession = pre_req_result[i]->getNetworkParams();
                            break;
                        }
                    }
                }
            }
        }

        if (retrieveAETitle.length())
        {
            _somiVLOG_WARN("Recommendation to use retrieve AE Title [%s] was made by device [%s:%s:%d]",
                retrieveAETitle.c_str(),
                retrieveSession.calledAE().c_str(),
                retrieveSession.calledHost().c_str(),
                retrieveSession.calledPort());
        }

        std::vector<somi::net::Address> targets;

        if (retrieveAETitle.length())
        {
            // first try to get source device by ae title, host name and port
            if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                    somi::net::Address(somi::net::Scheme::Type::any,
                        somi::net::Host(retrieveSession.calledHost()),
                        somi::net::Port(retrieveSession.calledPort()),
                        somi::net::Path(retrieveAETitle)),
                    [&targets]([[maybe_unused]] const auto& entry_index, const auto& entry)
                    {
                        targets.push_back(entry.address);
                    }))
            {
                // second try to search for retrieve device in list of the proxy targets by ae title
                for (size_t tp_idx = 0; tp_idx < proxyTargetAddress.size(); tp_idx++)
                {
                    auto tp_address = proxyTargetAddress[tp_idx];

                    if (getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                            tp_address,
                            [&targets]([[maybe_unused]] const auto& entry_index, [[maybe_unused]] const auto& entry) {}))
                    {
                        targets.push_back(tp_address);
                        break;
                    }
                }
            }

            // next request retrieve device from global list of remote devices
            if (targets.size() == 0
                && !getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                    somi::net::Address(somi::net::Scheme::Type::any,
                        somi::net::Host::Type::any,
                        somi::net::Port::Type::any,
                        somi::net::Path(retrieveAETitle)),
                    [&targets]([[maybe_unused]] const auto& entry_index, const auto& entry)
                    {
                        targets.push_back(entry.address);
                    }))
            {
                _somiVLOG_WARN(
                    "Can't find remote device with AE = %s, fallback to standard behaviour", retrieveAETitle.c_str());
            }
        }

        if (targets.size() == 0)
        {
            targets = proxyTargetAddress;
        }

        for (const auto& idx : targets)
        {
            SomiAeRemoteManager::index_type aeRemoteIndex;
            somi::net::Address aeRemoteAddress;
            std::string aeRemoteLocalAE;
            std::string aeRemoteLocalAddr;

            if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                    idx,
                    [&aeRemoteIndex, &aeRemoteAddress, &aeRemoteLocalAE, &aeRemoteLocalAddr](
                        const auto& entry_index, const auto& entry)
                    {
                        aeRemoteIndex = entry_index;
                        aeRemoteAddress = entry.address;
                        aeRemoteLocalAE = entry.localAe;
                        aeRemoteLocalAddr = entry.localAddr;
                    }))
            {
                _somiVLOG_ERR("Unable to get remote device record by address=%s", idx.toString().c_str());
                continue;
            }

            std::unique_ptr<somi::data::object> request = std::make_unique<somi::data::object>(req);

            // 1. calculate and set calling ae title
            std::string callingAE;

            // first, check AE in proxy settings
            callingAE = proxyMyAddress.path().toString();

            if (callingAE.length() == 0)
            {
                // next try to get AE from the remote device settings
                callingAE = aeRemoteLocalAE;
            }

            if (callingAE.length())
            {
                // support promiscuous mode
                if (callingAE == "*")
                {
                    request->setNetworkParams().callingAE(session.callingAE());
                }
                else
                {
                    request->setNetworkParams().callingAE(callingAE);
                }
            }
            else
            {
                request->setNetworkParams().callingAE(session.calledAE());
            }

            // 2. calculate and set calling host name (bind network ip address)
            std::string callingHost;

            // first try to get it from the proxy setting
            callingHost = proxyMyAddress.host().toString();

            if (callingHost.length() == 0)
            {
                // next check remote device setting
                callingHost = aeRemoteLocalAddr;
            }

            // apply binding host if it found
            if (callingHost.length())
            {
                // * or +
                if (callingHost.length() == 1)
                {
                    // not sure how this will work, disable for now
                    // nreq.setNetworkParams().callingHost(session.calledHost());
                }
                else
                {
                    // use binding address from the remote settings
                    request->setNetworkParams().callingHost(callingHost);
                }
            }

            _somiVLOG_WARN("C-MOVE proxy retrieving data from %s using SCU %s",
                aeRemoteAddress.toString().c_str(),
                request->getNetworkParams().callingAddress().toString().c_str());

            std::unique_ptr<somi::dicom::scu> scu;

            OFCondition cond
                = getAES()->getRemoteAEManager()->openSCU(request->getNetworkParams().callingAddress(), aeRemoteIndex, scu, 0);
            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Get remote device (%s) Failed: %s",
                    request->getNetworkParams().callingAddress().toString().c_str(),
                    DimseCondition::dump(temp_str, cond).c_str());
                return EC_IllegalParameter;
            }
            // copy connection id from scu object, we need this for chained logging
            // setLogChainId(scu->getLogChainId());

            _somiLOG_INFO("C-MOVE proxy Sub-SCU is initialized");

            chainLog(*scu);

            scu->showPresentationContexts(true);

            cond = scu->createAssociation();

            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                return cond;
            }
            else
            {
                std::string cgetSOPClassUID;

                std::unordered_map<std::string, std::unordered_map<std::string, int>> sops
                    = { { SOPClassUID, { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

                if (allowCGet || getAES()->get_aeDefaultTryProxyUsingGet())
                {
                    if (SOPClassUID == UID_MOVEPatientRootQueryRetrieveInformationModel)
                    {
                        cgetSOPClassUID = UID_GETPatientRootQueryRetrieveInformationModel;
                    }
                    else if (SOPClassUID == UID_MOVEStudyRootQueryRetrieveInformationModel)
                    {
                        cgetSOPClassUID = UID_GETStudyRootQueryRetrieveInformationModel;
                    }
                    else if (SOPClassUID == UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel)
                    {
                        cgetSOPClassUID = UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel;
                    }
                    else
                    {
                        cgetSOPClassUID = SOPClassUID;
                    }
                    if (cgetSOPClassUID.length())
                    {
                        sops[cgetSOPClassUID] = { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } };
                    }
                }
                scu->createPresentationContexts(session, sops);
                sops.clear();

                if ((allowCGet || getAES()->get_aeDefaultTryProxyUsingGet()) && cgetSOPClassUID.length())
                {
                    // add all supported sop classes
                    for (int classIndex = 0; classIndex < numberOfDcmLongSCUStorageSOPClassUIDs; classIndex++)
                    {
                        sops[std::string(dcmLongSCUStorageSOPClassUIDs[classIndex])] = {};
                    }
                    scu->createPresentationContexts(session, sops, ASC_SC_ROLE_SCP);
                }

                // request association
                cond = scu->requestAssociation();
                if (cond.bad())
                {
                    _somiVLOG_ERR("CMOVE PROXY: Can't request association: [%s->%s], %s",
                        scu->getCallingAddress().toString().c_str(),
                        scu->getCalledAddress().toString().c_str(),
                        cond.text());
                    return cond;
                }
                else
                {
                    if ((allowCGet || getAES()->get_aeDefaultTryProxyUsingGet()) && cgetSOPClassUID.length()
                        && scu->findAcceptedPresentationContextID(cgetSOPClassUID.c_str()))
                    {
                        somiVLOG_WARN("First try to proxy using C-GET class %s", cgetSOPClassUID.c_str());

                        SomiDcmProxyGetCallback cbgetCallback(moveMsgID,
                            scu->getCalledAddress().path().toString(),
                            scu->getCallingAddress(),
                            session.calledAddress(),
                            &m_cancelled);

                        chainLog(&cbgetCallback);

                        cond = scu->getSCU(*(request->getDset()), cgetSOPClassUID, priority, &cbgetCallback);
                        if (cond.bad())
                        {
                            _somiVLOG_WARN("PROXY Failed execute C-GET from %s '%s', switching to c-move method",
                                scu->getCalledAddress().toString().c_str(),
                                cond.text());

                            _somiVLOG_WARN("Re-establishing association to %s (negotiate only C-MOVE)",
                                scu->getCalledAddress().toString().c_str());

                            scu->releaseAssociation(true);

                            cond = scu->requestAssociation();
                            if (cond.bad())
                            {
                                _somiVLOG_ERR("CMOVE PROXY: Failed to re-establish association: [%s->%s], %s",
                                    scu->getCallingAddress().path().toString().c_str(),
                                    scu->getCalledAddress().toString().c_str(),
                                    cond.text());
                                return cond;
                            }
                        }
                        else
                        {
                            _somiVLOG_WARN("PROXY Successfull C-GET from %s (%d objects %d failed)",
                                scu->getCallingAddress().toString().c_str(),
                                cbgetCallback.getImagesReceived(),
                                cbgetCallback.getNumFailedResponses());

                            return cond;
                        }
                    }

                    SomiDcmProxyMoveSCUCallback cbmoveCallback;

                    chainLog(&cbmoveCallback);

                    scu->moveSCU(moveMsgID, *(request->getDset()), SOPClassUID, priority, "", &cbmoveCallback);
                    if (cond.good())
                    {
                        _somiVLOG_WARN(
                            "Proxy retrieve sub-scu finished, %d failed responses", cbmoveCallback.getNumFailedResponses());
                    }
                    else
                    {
                        _somiVLOG_WARN("Proxy retrieve sub-scu failed %s", cond.text());
                        return cond;
                    }
                }
            }
        }

        _somiLOG_WARN("C-MOVE proxy data requestor is finished");

        getAES()->update_proxyCMoveRequests(1);

        return EC_Normal;
    }

    void cancel()
    {
        m_cancelled = true;
    }

protected:
private:
    volatile bool m_cancelled;
};

class SomiProxyRequestWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiProxyRequestWorker(uint64_t worker_id) : somi::parallel::worker(worker_id), m_taskID(0)
    {
    }

    SomiProxyRequestWorker(uint64_t worker_id, DIC_US taskID) : somi::parallel::worker(worker_id), m_taskID(taskID)
    {
    }

    DIC_US getTaskID() const
    {
        return m_taskID;
    }

    void setTaskID(DIC_US id)
    {
        m_taskID = id;
    }

    virtual void notify(const somi::net::DicomSession& session,
        const std::string& SOPClassUID,
        const std::string& TransferSyntax,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        bool removeFile)
        = 0;

private:
    DIC_US m_taskID;
};

class SomiProxyRequestMoveWorker : public SomiProxyRequestWorker
{
public:
    SomiProxyRequestMoveWorker(uint64_t worker_id,
        const SomiProxyManager::index_type& rule_index,
        std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
        DIC_US moveMsgID,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req)
    : SomiProxyRequestWorker(worker_id)
    , m_box(box)
    , m_moveMsgID(moveMsgID)
    , m_rule_index(rule_index)
    , m_SOPClassUID(SOPClassUID)
    , m_priority(priority)
    , m_session(session)
    , m_req(req)
    , m_allowCGet(false)
    {
        setTaskID(m_moveMsgID);

        m_cond = EC_Normal;

        mover = std::make_unique<SomiProxyRequest>();
    }

    void cancel() override final
    {
        SomiProxyRequestWorker::cancel();
        if (mover)
            mover->cancel();

        m_box->cancel();
    }

    void notify(const somi::net::DicomSession& session,
        const std::string& SOPClassUID,
        const std::string& TransferSyntax,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        bool removeFile) override
    {
        m_box->addObject(session, SOPClassUID, TransferSyntax, SOPInstanceUID, fileName, removeFile);
    }

    bool allowCGet() const
    {
        return m_allowCGet;
    }

    void allowCGet(bool value)
    {
        m_allowCGet = value;
    }

protected:
private:
    void run() override final
    {
        mover->setLogChainId(this->getLogChainId());
        chainLog(*mover);

        m_cond = mover->cmove(m_rule_index, m_box, m_moveMsgID, m_SOPClassUID, m_priority, m_session, m_req, m_allowCGet);

        m_box->finish();
    }

    std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> m_box;
    DIC_US m_moveMsgID;
    SomiProxyManager::index_type m_rule_index;
    std::string m_SOPClassUID;
    T_DIMSE_Priority m_priority;
    somi::net::DicomSession m_session;
    somi::data::object m_req;
    bool m_allowCGet;

    OFCondition m_cond;

    std::unique_ptr<SomiProxyRequest> mover;
};

// proxy request manager
SomiProxyRequestManager::SomiProxyRequestManager(unsigned int workers)
: somi::parallel::activemanager(workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_PROXY_LOG)
{
}

SomiProxyRequestManager::~SomiProxyRequestManager()
{
    _somiLOG_WARN("Stopping proxy request manager");
}

OFCondition SomiProxyRequestManager::proxyCommitmentNActionRequest(const SomiProxyManager::index_type& rule_index,
    const somi::net::DicomSession& session,
    const T_DIMSE_N_ActionRQ& rq,
    const DcmDataset& rqData,
    DcmDataset& result) const
{
    if (cancelled())
        return EC_IllegalCall;

    SomiProxyRequest worker_;

    worker_.setLogChainId(session.cid());
    chainLog(&worker_);

    return worker_.commitment(rule_index, session, rq, rqData, result);
}

OFCondition SomiProxyRequestManager::proxyCommitmentNReportRequest(const somi::net::DicomSession& session,
    const T_DIMSE_N_EventReportRQ& rq,
    const DcmDataset& rqData,
    const somi::list& parameters) const
{
    if (cancelled())
        return EC_IllegalCall;

    SomiProxyRequest worker_;

    worker_.setLogChainId(session.cid());
    chainLog(&worker_);

    return worker_.commitment_report(session, rq, rqData, parameters);
}

OFCondition SomiProxyRequestManager::proxyCFindRequest(const SomiProxyManager::index_type& rule_index,
    const std::string& SOPClassUID,
    T_DIMSE_Priority priority,
    const somi::net::DicomSession& session,
    const somi::data::object& req,
    std::vector<std::unique_ptr<somi::data::object>>& res) const
{
    if (cancelled())
        return EC_IllegalCall;

    SomiProxyRequest worker_;

    worker_.setLogChainId(session.cid());
    chainLog(&worker_);

    return worker_.cfind(rule_index, SOPClassUID, priority, session, req, res, true, false);
}

OFCondition SomiProxyRequestManager::proxyMoveRequest(const SomiProxyManager::index_type& rule_index,
    std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
    DIC_US moveMsgID,
    const std::string& SOPClassUID,
    T_DIMSE_Priority priority,
    const somi::net::DicomSession& session,
    const somi::data::object& req)
{
    if (cancelled())
        return EC_IllegalCall;

    std::unique_ptr<SomiProxyRequestMoveWorker> worker_
        = std::make_unique<SomiProxyRequestMoveWorker>(0, rule_index, box, moveMsgID, SOPClassUID, priority, session, req);

    worker_->setLogChainId(session.cid());
    chainLog(*worker_);

    auto locker = acquireManagerWriteLock();

    m_tasks.emplace_back(std::move(worker_));

    return EC_Normal;
}

void SomiProxyRequestManager::notifyMoveRequest(DIC_US moveMsgID,
    const somi::net::DicomSession& session,
    const std::string& SOPClassUID,
    const std::string& TransferSyntax,
    const std::string& SOPInstanceUID,
    const std::string& fileName,
    bool removeFile)
{
    enumWorkers(
        [&](auto& worker_) -> bool
        {
            SomiProxyRequestWorker& w = static_cast<SomiProxyRequestWorker&>(worker_);
            if (w.getTaskID() == moveMsgID)
            {
                w.notify(session, SOPClassUID, TransferSyntax, SOPInstanceUID, fileName, removeFile);
                return false;
            }
            return true;
        });
}

OFCondition SomiProxyRequestManager::proxyGetRequest(const SomiProxyManager::index_type& rule_index,
    std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
    DIC_US moveMsgID,
    const std::string& SOPClassUID,
    T_DIMSE_Priority priority,
    const somi::net::DicomSession& session,
    const somi::data::object& req)
{
    if (cancelled())
        return EC_IllegalCall;

    std::unique_ptr<SomiProxyRequestMoveWorker> worker_
        = std::make_unique<SomiProxyRequestMoveWorker>(0, rule_index, box, moveMsgID, SOPClassUID, priority, session, req);

    worker_->setLogChainId(session.cid());
    worker_->allowCGet(true);
    chainLog(*worker_);

    auto locker = acquireManagerWriteLock();

    m_tasks.push_back(std::move(worker_));

    return EC_Normal;
}

std::unique_ptr<somi::worker> SomiProxyRequestManager::makeNextWorker(somi::worker::worker_id_t id)
{
    if (m_tasks.empty())
        return nullptr;

    std::unique_ptr<somi::worker> r = std::move(m_tasks.front());
    m_tasks.pop_front();
    r->setWorkerID(id);

    return r;
}
