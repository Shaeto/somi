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
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>
#include <somi/data/sequence.h>
#include <somi/data/keyvalues.h>
#include <somi/priorman.h>
#include <somi/storages.h>
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>
#include <somi/utils/utils.h>
#include <somi/pullman.h>
#include <somi/scripting/context.h>
#include <somi/scripting/library.h>
#include <somi/machine/library.h>
#include <somi/messenger.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcvrda.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofdate.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/machine.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/priorentry.h>
#include <somi/scripting/factory.h>
#include <somi/scripting/interpreter.h>
#include <somi/storagebase.h>
#include <somi/worker.h>
#include <memory>
#include <algorithm>
#include <functional>
#include <list>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/*
  Менеджер исполнения заявок на скачивание предыдущих DICOM исследований
*/

class SomiDcmFindSCUPriormanCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    SomiDcmFindSCUPriormanCallback(somi::net::Address address, unsigned int cancelAfterNResponses)
    : remote_address(address)
    , cancelAfterNResponses_(cancelAfterNResponses)
    {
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
            std::stringstream stream;
            stream << DcmObject::PrintHelper(*responseIdentifiers);
            _somiLOG_WARN(stream.str());

            if (qrlevel.empty())
            {
                if (responseIdentifiers->findAndGetOFString(DCM_QueryRetrieveLevel, qrlevel).bad())
                {
                    qrlevel = "STUDY";
                }
            }

            responses.emplace_back(new somi::data::object(*responseIdentifiers));
        }
        /* should we send a cancel back ?? */
        if (cancelAfterNResponses_ > 0)
        {
            if (static_cast<int>(cancelAfterNResponses_) == responseCount)
            {
                _somiVLOG_INFO("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
                OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
                if (cond.bad())
                {
                    std::string temp_str;
                    _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                }
            }
            else if (static_cast<int>(cancelAfterNResponses_) < (responseCount - 10))
            {
                // wtf? c-find-cancel was ignored
                ASC_dropAssociation(assoc_);
            }
        }
    }

public:
    std::string qrlevel;
    std::vector<std::unique_ptr<somi::data::object>> responses;
    somi::net::Address remote_address;

private:
    /// if non-negative, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
    unsigned int cancelAfterNResponses_;
};

// SomiPriorRequestParameters
SomiPriorRequestParameters::SomiPriorRequestParameters(const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    unsigned int fetchLimit,
    unsigned int findLimit,
    unsigned int exeDelay,
    const std::vector<somi::net::Address>& sources,
    somi::props::PriorEntry::ReqType reqType,
    const std::string& filterScript,
    std::unique_ptr<somi::data::object> src_mo,
    std::unique_ptr<somi::data::object> req)
: m_req(std::move(req))
, m_src_mo(std::move(src_mo))
, m_source_pos(0)
, m_sources(sources)
, m_reqType(reqType)
, m_callingAddress(callingAddress)
, m_calledAddress(calledAddress)
, m_filterScript(filterScript)
, m_fetchLimit(fetchLimit)
, m_findLimit(findLimit)
, m_exeDelay(exeDelay)
{
    if (m_src_mo != nullptr)
    {
        m_studyUid = m_src_mo->getStudyInstanceUid();
        m_storageName = m_src_mo->getStorageName();

        m_name = "study [" + m_storageName + ":" + m_studyUid + ":" + m_src_mo->getElementAsString(DCM_PatientName) + ":"
            + m_src_mo->getElementAsString(DCM_PatientID) + ":" + m_src_mo->getElementAsString(DCM_AccessionNumber)
            + "], requestor ='" + m_callingAddress.toString() + "' dest=[" + m_calledAddress.toString() + "]";
    }

    m_added = getUpTimeSeconds();

    setLogPrefix(m_name);
}

SomiPriorRequestParameters::~SomiPriorRequestParameters()
{
}

bool SomiPriorRequestParameters::validate()
{
    if (!m_req)
        return false;

    std::string qrLevel = m_req->getElementAsString(DCM_QueryRetrieveLevel);
    if (qrLevel.empty())
    {
        m_req->setElement(DCM_QueryRetrieveLevel, "STUDY");
    }

    if (!m_req->checkExists(DCM_StudyInstanceUID))
    {
        m_req->setElement(DCM_StudyInstanceUID, "");
    }

    if (!m_req->checkExists(DCM_StudyDate))
    {
        m_req->setElement(DCM_StudyDate, "");
    }

    _somiVLOG_WARN("Prior request object:\n%s", m_req->toString().c_str());

    return true;
}

void SomiPriorRequestParameters::startSourceServers()
{
    m_source_pos = 0;
}

std::unique_ptr<somi::dicom::scu> SomiPriorRequestParameters::getNextSCU()
{
    if (m_source_pos < m_sources.size())
    {
        somi::net::Address scp_address = m_sources[m_source_pos++];

        if (scp_address.defined())
        {
            std::unique_ptr<somi::dicom::scu> scu;

            OFCondition cond = getAES()->getRemoteAEManager()->openSCU(
                SomiAeRemoteManager::MatchType::kFull, m_callingAddress, scp_address, scu, 0);
            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                return nullptr;
            }
            // copy connection id from scu object, we need this for chained logging
            // setLogChainId(scu->getLogChainId());
            _somiLOG_INFO("SCU is initialized");

            return scu;
        }
        else
        {
            _somiVLOG_ERR("Invalid SCP address [%s]", scp_address.toString().c_str());
        }
    }

    return NULL;
}

// SomiPriorRequestWorker
SomiPriorRequestWorker::SomiPriorRequestWorker(uint64_t worker_id, std::unique_ptr<SomiPriorRequestParameters> params)
: somi::parallel::worker(worker_id)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMPRIORS_LOG)
, m_params(std::move(params))
{
    m_retry = true;

    setLogChainId(m_params->getLogChainId());
}

SomiPriorRequestWorker::~SomiPriorRequestWorker(void)
{
}

void SomiPriorRequestWorker::run()
{
    if (m_params)
    {
        if (!m_params->validate())
        {
            m_retry = false;
            _somiVLOG_ERR("Failed to validate prior request parameters for '%s:%s'",
                m_params->getStudyStorageName().c_str(),
                m_params->getStudyUid().c_str());
            return;
        }

        // list of discovered prior studies
        std::vector<std::unique_ptr<somi::data::object>> found_priors;

        // discovered SOP classes for every study
        std::unordered_map<std::string, std::unordered_map<std::string, int>> studiesSOPClasses;

        m_params->startSourceServers();

        std::unique_ptr<somi::dicom::scu> scu;
        while ((scu = m_params->getNextSCU()))
        {
            // copy connection id from scu object, we need this for chained logging
            // setLogChainId(pscu->getLogChainId());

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
                      // also lets negotiate C-GET we will use later to decide if the method is available
                      { UID_GETStudyRootQueryRetrieveInformationModel,
                          { { UID_LittleEndianExplicitTransferSyntax, 1 }, { "^AddDefaultSyntaxes", 0 } } } };

            scu->createPresentationContexts(session, sops);

            // request association
            cond = scu->requestAssociation();
            if (cond.bad())
            {
                _somiVLOG_ERR("Can't request association: [%s->%s], %s, %s",
                    scu->getCallingAddress().toString().c_str(),
                    scu->getCalledAddress().toString().c_str(),
                    m_params->getName().c_str(),
                    cond.text());
                continue;
            }

            SomiDcmFindSCUPriormanCallback cbfindStudyCallback(scu->getCalledAddress(), m_params->getFindLimit());

            scu->chainLog(&cbfindStudyCallback);

            DcmDataset* requestDataset = m_params->requestDataset()->getDset();

            if (!requestDataset)
            {
                cond = EC_IllegalParameter;
            }
            else
            {
                cond = scu->findSCU(*requestDataset,
                    UID_FINDStudyRootQueryRetrieveInformationModel,
                    DIMSE_PRIORITY_LOW,
                    0,
                    NULL,
                    &cbfindStudyCallback);
            }

            if (cond.good() && cbfindStudyCallback.qrlevel != "STUDY")
            {
                cond = makeOFCondition(OFM_dcmnet,
                    DIMSEC_BADMESSAGE,
                    OF_error,
                    (std::string("Wrong prior study record type [") + cbfindStudyCallback.qrlevel + "]").c_str());
            }

            if (cond.good() || (cond == DIMSE_NODATAAVAILABLE && cbfindStudyCallback.responses.size()))
            {
                std::string aeLocalStorageName;

                _somiVLOG_WARN("Received %u find_prior records for %s (from %u maximum allowed)",
                    static_cast<unsigned int>(cbfindStudyCallback.responses.size()),
                    m_params->getName().c_str(),
                    m_params->getFindLimit());

                if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtMoveOnly
                    && !scu->findAcceptedPresentationContextID(UID_GETStudyRootQueryRetrieveInformationModel))
                {
                    // C-GET is not supported by the remote side
                    if (m_params->getReqType() == somi::props::PriorEntry::ReqType::kPrtGetOnly)
                    {
                        _somiVLOG_ERR("%s does not support C-GET please change method or call to the source device admin",
                            m_params->getName().c_str());
                        continue;
                    }
                    else
                    {
                        _somiLOG_WARN("C-GET is not available, switching to C-Move Only");
                    }
                    // change Get/Move to Move only
                    m_params->setReqType(somi::props::PriorEntry::ReqType::kPrtMoveOnly);
                }

                if (m_params->calledAddress().defined())
                {
                    if (!getAES()->getLocalAEManager()->findEntry(m_params->calledAddress(),
                            [&aeLocalStorageName]([[maybe_unused]] const auto& index, const auto& entry)
                            {
                                aeLocalStorageName = entry.name;
                            }))
                    {
                        _somiVLOG_ERR("Unable to get local device '%s'", m_params->calledAddress().toString().c_str());
                        return;
                    }
                }


                // validate, filter and sort list of the priors
                for (auto& prstudy : cbfindStudyCallback.responses)
                {
                    std::string studyUID;

                    studyUID = prstudy->getElementAsString(DCM_StudyInstanceUID);
                    if (studyUID.length())
                    {
                        std::shared_ptr<SomiStorage> storage = getStorageManager()->getStorageByName(aeLocalStorageName);
                        if (storage)
                        {
                            _somiVLOG_DEBUG("Opened storage %s", aeLocalStorageName.c_str());
                        }
                        else
                        {
                            if (aeLocalStorageName.length())
                            {
                                _somiVLOG_ERR("Failed to open dicom storage '%s'", aeLocalStorageName.c_str());
                            }
                        }
                        if (studyUID == m_params->getStudyUid() || (storage && storage->isStudyExists(studyUID)))
                        {
                            // skip study
                            _somiVLOG_WARN(
                                "Skip study %s:%s, we already have it", aeLocalStorageName.c_str(), studyUID.c_str());
                            continue;
                        }
                    }
                    else
                    {
                        _somiLOG_ERR("Unable to get prior study UID");
                        continue;
                    }

                    if (m_params->getReqType() != somi::props::PriorEntry::ReqType::kPrtMoveOnly
                        && m_params->calledAddress().defined())
                    {
                        if (m_params->discoverStudySOPClasses())
                        {
                            // okay, we will use c-get later, need to discover all sop classes and transfer syntaxes
                            // available for this study
                            std::string findRemoteAE = cbfindStudyCallback.remote_address.path();
                            std::vector<std::string> studyRetrieveAE;
                            prstudy->getElementAsStrings(studyRetrieveAE, DCM_RetrieveAETitle);

                            if (studyRetrieveAE.size())
                            {
                                if (!std::any_of(studyRetrieveAE.cbegin(),
                                        studyRetrieveAE.cend(),
                                        [&findRemoteAE](const auto& s)
                                        {
                                            return s == findRemoteAE;
                                        }))
                                {
                                    std::string s = prstudy->getElementAsString(DCM_RetrieveAETitle);

                                    _somiVLOG_WARN("Retrieve AE title for study %s does not match requested - '%s' != '%s'",
                                        studyUID.c_str(),
                                        s.c_str(),
                                        findRemoteAE.c_str());
                                    continue;
                                }
                            }

                            // enumerate list of study series
                            SomiDcmFindSCUPriormanCallback cbfindSeriesCallback(scu->getCalledAddress(), 0);

                            DcmDataset seriesData;

                            seriesData.putAndInsertString(DCM_QueryRetrieveLevel, "SERIES");
                            seriesData.putAndInsertString(DCM_SeriesInstanceUID, "");
                            seriesData.putAndInsertOFStringArray(DCM_StudyInstanceUID, studyUID);

                            cond = scu->findSCU(seriesData,
                                UID_FINDStudyRootQueryRetrieveInformationModel,
                                DIMSE_PRIORITY_LOW,
                                0,
                                NULL,
                                &cbfindSeriesCallback);

#if 0
                            if (prseries.qrlevel != "SERIES")
                                continue;
#endif

                            if (cond.good())
                            {
                                // going deeper to IMAGE level

                                for (const auto& prseries : cbfindSeriesCallback.responses)
                                {
                                    std::string seriesUID = prseries->getElementAsString(DCM_StudyInstanceUID);

                                    if (seriesUID.empty())
                                        continue;

                                    SomiDcmFindSCUPriormanCallback cbfindImagesCallback(scu->getCalledAddress(), 0);

                                    DcmDataset imageData;

                                    imageData.putAndInsertString(DCM_QueryRetrieveLevel, "IMAGE");
                                    imageData.putAndInsertString(DCM_SOPInstanceUID, "");
                                    imageData.putAndInsertString(DCM_SOPClassUID, "");
                                    imageData.putAndInsertString(DCM_InstanceNumber, "");
                                    imageData.putAndInsertOFStringArray(DCM_StudyInstanceUID, studyUID);
                                    imageData.putAndInsertOFStringArray(DCM_SeriesInstanceUID, seriesUID);

                                    cond = scu->findSCU(imageData,
                                        UID_FINDStudyRootQueryRetrieveInformationModel,
                                        DIMSE_PRIORITY_LOW,
                                        0,
                                        NULL,
                                        &cbfindImagesCallback);

#if 0
                                            if (prseries.qrlevel != "IMAGE")
                                                continue;
#endif

                                    if (cond.good())
                                    {
                                        for (const auto& image : cbfindImagesCallback.responses)
                                        {
                                            std::string sopClassUID = image->getElementAsString(DCM_SOPClassUID);

                                            if (sopClassUID.empty())
                                                continue;

                                            studiesSOPClasses[studyUID][sopClassUID] = 1;
                                        }

                                        _somiLOG_INFO(
                                            "Successfully loaded list of images and sop classes, we are ready for c-get now");
                                    }
                                }
                            }
                        }
                    }

                    prstudy->setNetworkParams(session);

                    found_priors.emplace_back(std::move(prstudy));
                }
            }
            else
            {
                _somiVLOG_ERR("C-Find returned error '%s'", cond.text());
            }
        }

        sort(found_priors.begin(),
            found_priors.end(),
            [](const std::unique_ptr<somi::data::object>& a, std::unique_ptr<somi::data::object>& b)
            {
                OFDate a_study_date;
                OFDate b_study_date;

                std::string studyDate = a->getElementAsString(DCM_StudyDate);
                if (studyDate.empty())
                    studyDate = "19000101";

                if (DcmDate::getOFDateFromString(studyDate, a_study_date).bad())
                {
                    a_study_date.setCurrentDate();
                }

                studyDate = b->getElementAsString(DCM_StudyDate);
                if (studyDate.empty())
                    studyDate = "19000101";

                if (DcmDate::getOFDateFromString(studyDate, b_study_date).bad())
                {
                    b_study_date.setCurrentDate();
                }

                return a_study_date < b_study_date;
            });

        if (found_priors.size() && m_params->getFilterScript().length())
        {
            _somiVLOG_INFO("Running priors scripting engine (%" SIZE_T_FMT "u)", m_params->getFilterScript().length());

            std::unique_ptr<somi::lua::Interpreter> dscr = somi::lua::getFactory()->allocate(this);
            dscr->setExecutionTimeout(10);

            OFCondition cond = dscr->loadString(m_params->getFilterScript(), "prior-filter");
            if (cond.bad())
            {
                _somiVLOG_ERR("Unable to load script! [%s]", cond.text());
            }
            else
            {
                _somiLOG_WARN("Running script...");

                auto moSrc = std::make_unique<somi::data::object>();

                if (m_params->sourceDataset())
                    *moSrc = *(m_params->sourceDataset());

                somi::lua::Context state(nullptr,
                    somi::lua::getFactory(),
                    getLogStorageFactory(),
                    somi::data::getKeyValues(),
                    somi::data::getSequences(),
                    somi::machine::getMachine(),
                    getIPCMessenger(),
                    getAES()->getLocalAEManager(),
                    getAES()->getRemoteAEManager());

                state.data().insert(std::move(moSrc), "dicom", 0);
                state.data().insert(std::move(found_priors), "dicoms");

                cond = dscr->execute(state);
                if (cond.bad())
                {
                    _somiVLOG_ERR("Script failed: %s", cond.text());
                    _somiLOG_ERR("Continue to use original list of priors!");

                    OFCondition ctx_cond = state.data().take(found_priors, "dicoms");
                    if (ctx_cond.bad())
                    {
                        _somiVLOG_ERR("Failed to take list of priors from the interpreter context: %s", ctx_cond.text());
                    }
                }
                else
                {
                    OFCondition ctx_cond = state.data().take(found_priors, "dicoms");

                    if (ctx_cond.bad())
                    {
                        _somiVLOG_ERR("Failed to take list of priors from the interpreter context: %s", ctx_cond.text());
                    }
                    else
                    {
                        _somiVLOG_WARN("Script returned %u records", static_cast<unsigned int>(found_priors.size()));
                    }
                }
            }
        }

        if (found_priors.size())
        {
            _somiVLOG_WARN("Have %u priors in the sorted list, will fetch only first %u studies",
                static_cast<unsigned int>(found_priors.size()),
                m_params->getFetchLimit());

            unsigned int snum = 0;
            for (auto it = found_priors.begin(); it != found_priors.end() && snum < m_params->getFetchLimit(); it++)
            {
                std::string studyUid;

                if (!it->get())
                {
                    _somiLOG_ERR("bogus prior study info record (1)");
                    continue;
                }

                studyUid = it->get()->getElementAsString(DCM_StudyInstanceUID);

                if (studyUid.empty())
                {
                    // todo: write log ?
                    continue;
                }

                std::unordered_map<std::string, int> studySOPClasses;

                if (studiesSOPClasses.find(studyUid) != studiesSOPClasses.end())
                    studySOPClasses = studiesSOPClasses[studyUid];

                if (m_params->calledAddress().defined())
                {
                    // pull study !
                    getDicomStudyPullerRequestManager()->pullStudy(studyUid,
                        studySOPClasses,
                        getLogChainId(),
                        m_params->callingAddress(),
                        m_params->calledAddress(),
                        it->get()->getNetworkParams().calledAddress(),
                        m_params->getReqType());
                }
                else
                {
                    // move priors to external application title

                    // pull study !
                    getDicomStudyPullerRequestManager()->pullStudy(studyUid,
                        studySOPClasses,
                        getLogChainId(),
                        m_params->callingAddress(),
                        m_params->calledAddress(),
                        it->get()->getNetworkParams().calledAddress(),
                        somi::props::PriorEntry::ReqType::kPrtMoveOnly);
                }
                snum++;
            }
        }
    }
}

SomiPriorRequestManager::SomiPriorRequestManager(unsigned int workers)
: somi::parallel::activemanager(workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMPRIORS_LOG)
{
    m_time_check_slow_workers = 0;
}

SomiPriorRequestManager::~SomiPriorRequestManager(void)
{
}

void SomiPriorRequestManager::workBegin()
{
    somi::parallel::activemanager::workBegin();
}

void SomiPriorRequestManager::manage()
{
    //    auto locker = acquireManagerWriteLock();

    somi::parallel::activemanager::manage();

    uint64_t now = getUpTimeSeconds();

    if (now > m_time_check_slow_workers)
    {
        size_t num_slow_workers = getNumSlowWorkers(PRIOR_PULLER_WORKER_TIME_LIMIT);
        if (num_slow_workers > 0)
        {
            _somiVLOG_WARN("%u of %u pullers is running > %u secs!",
                static_cast<unsigned int>(num_slow_workers),
                static_cast<unsigned int>(numActiveWorkers()),
                static_cast<unsigned int>(PRIOR_PULLER_WORKER_TIME_LIMIT));
        }
        m_time_check_slow_workers = now + PRIOR_PULLER_WORKER_TIME_LIMIT + 10;
    }
}

std::unique_ptr<somi::worker> SomiPriorRequestManager::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    uint64_t uptime = getUpTimeSeconds();

    // search for appropriate task
    for (auto it = m_tasks.begin(); it != m_tasks.end(); it++)
    {
        unsigned int taskExeDelay = it->get()->getExecuteDelay();
        if (taskExeDelay)
        {
            // task has the execution delay, lets check if we can begin it now
            if (uptime < (it->get()->getTimeAdded() + taskExeDelay))
            {
                continue;
            }
        }

        std::unique_ptr<SomiPriorRequestWorker> worker_ = std::make_unique<SomiPriorRequestWorker>(worker_id, std::move(*it));
        m_tasks.erase(it);
        if (worker_ == nullptr)
        {
            _somiLOG_ERR("Memory exhausted!");
            return nullptr;
        }
        chainLog(*worker_);
        return worker_;
    }
    return nullptr;
}

void SomiPriorRequestManager::workDone()
{
    _somiLOG_WARN("Stopping prior request manager");
    somi::parallel::activemanager::workDone();
}

bool SomiPriorRequestManager::processRequest(const somi::net::Address& callingAddress,
    const somi::net::Address& dstAddress,
    unsigned int fetchLimit,
    unsigned int findLimit,
    unsigned int exeDelay,
    const std::vector<somi::net::Address>& sources,
    somi::props::PriorEntry::ReqType reqType,
    const std::string& filterScript,
    std::unique_ptr<somi::data::object> src_mo,
    std::unique_ptr<somi::data::object> req)
{
    uint64_t cid = 0;

    if (src_mo)
    {
        cid = src_mo->getNetworkParams().cid();
    }

    SomiPriorRequestParameters* params = new SomiPriorRequestParameters(callingAddress,
        dstAddress,
        fetchLimit,
        findLimit,
        exeDelay,
        sources,
        reqType,
        filterScript,
        std::move(src_mo),
        std::move(req));

    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(cid));
    LOCAL_LOG(cid_log).addLogMetainfo("DELAY", std::to_string(exeDelay));

    _somiVLLOG_WARN(cid_log, "Queued [Search and fetch priors request %s]", params->getName().c_str());

    if (cid)
    {
        params->setLogChainId(cid);
    }
    chainLog(params);

    {
        auto locker = acquireManagerWriteLock();
        m_tasks.emplace_back(params);
    }

    wakeUpManager();

    return true;
}
