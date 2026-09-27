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
#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcdatutl.h>

#include <somi/global_path.h>
#include <somi/dsi.h>
#include <somi/dicom/scudcm.h>
#include "DicomNetwork.h"

SomiDcmScuW::SomiDcmScuW(SomiLogStorage* log) : SomiLogger()
{
    if (log)
    {
        setLogStorage(log);
    }
}

OFCondition SomiDcmScuW::open(
    const std::string& callingAddress, const std::string& calledAddress, unsigned int timeout, unsigned pdu_size)
{
    somi::dicom::scu_context ctx(getWorkPath());
    auto scu = std::make_unique<somi::dicom::scudcm>(*this, std::move(ctx));
    chainLog(*scu);
    OFCondition cond = scu->open(somi::net::Address(callingAddress),
        somi::net::Address(calledAddress),
        timeout,
        timeout,
        false,
        pdu_size,
        std::nullopt,
        std::nullopt);
    if (cond.bad())
        return cond;
    m_scu = std::move(scu);
    return EC_Normal;
}

SomiDcmScuW::~SomiDcmScuW()
{
}

void SomiDcmScuW::close()
{
    if (m_scu)
        m_scu->close();
    m_scu.reset();
}

OFCondition SomiDcmScuW::createAssociation()
{
    if (!m_scu)
        return EC_IllegalCall;
    return m_scu->createAssociation();
}

OFCondition SomiDcmScuW::requestAssociation()
{
    if (!m_scu)
        return EC_IllegalCall;
    return m_scu->requestAssociation();
}

OFCondition SomiDcmScuW::addPresentationContext(const std::string& sopClassUid, const std::list<std::string>& transferSyntaxes)
{
    if (!m_scu)
        return EC_IllegalCall;
    return m_scu->addPresentationContext(sopClassUid, transferSyntaxes);
}

OFCondition SomiDcmScuW::addPresentationContextsFromFiles(const std::list<std::string>& fileList)
{
    std::string name, value;
    std::string sopClassUID, sopInstanceUID, transferSyntaxUID;
    somi::dsi::node list;

    // create with limited tags buf size - we don't need it
    list.create(16);
    int num_failed = 0;

    for (const auto& name : fileList)
    {
        OFCondition cond
            = DcmDataUtil::getSOPInstanceFromFile(name, sopClassUID, sopInstanceUID, transferSyntaxUID, ERM_autoDetect);

        if (cond.good())
        {
            if (sopClassUID.length() && transferSyntaxUID.length())
            {
                somi::dsi::node* sopItem = list.findSubStr(sopClassUID);
                if (!sopItem)
                {
                    sopItem = list.addSubItem(sopClassUID, true, true, 16);
                }
                sopItem->add(transferSyntaxUID, "");
            }
            else
            {
                _somiVLOG_WARN("Empty SOP Class Uid or Transfer Syntax Uid in dataset of %s", name.c_str());
                num_failed++;
            }
        }
        else
        {
            _somiVLOG_WARN("Failed to get SOP Class Uid and Transfer Syntax Uid from file: %s", name.c_str());
            num_failed++;
        }
    }

    if (num_failed == fileList.size())
    {
        return makeOFCondition(
            OFM_dcmnet, 0x7D73, OF_error, "Failed to create presentation contexts for the list of input files");
    }

    // iterate list if sop classes
    for (unsigned int i = 0; i < list.get_num_strs(); i++)
    {
        somi::dsi::str_item* sopSubStr = list.get_str(i);
        std::string sopUid = std::string{ list.get_str_name(sopSubStr) };
        somi::dsi::node* sopItem = dsiStrItem2Object(sopSubStr);

        if (!sopUid.empty() && sopItem)
        {
            // iterate list of transfer syntaxes of the selected sop class uid
            for (unsigned int j = 0; j < sopItem->get_num_strs(); j++)
            {
                somi::dsi::str_item* xfrStr = sopItem->get_str(j);
                std::string xfrUid = std::string{ sopItem->get_str_name(xfrStr) };

                if (!xfrUid.empty())
                {
                    std::list<std::string> xfrList;

                    xfrList.emplace_back(xfrUid);
                    if (addPresentationContext(sopUid, xfrList).bad())
                    {
                        _somiVLOG_WARN("Failed to create presentation context for %s:%s", sopUid.c_str(), xfrUid.c_str());
                    }
                }
            }
        }
    }

    if (num_failed)
    {
        _somiVLOG_WARN("Failed to create presentation contexts for %d of total %d input files, return OK status",
            num_failed,
            (int) fileList.size());
    }

    return EC_Normal;
}

OFCondition SomiDcmScuW::get(const std::string& root, DcmDataset& request, SomiDcmGetSCUCallback& cb)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->getSCU(request, UID_GETStudyRootQueryRetrieveInformationModel, DIMSE_PRIORITY_MEDIUM, &cb);
}

OFCondition SomiDcmScuW::storeFile(const std::string& fname)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->storeFile(fname.c_str(), NULL, NULL);
}

OFCondition SomiDcmScuW::store(DcmFileFormat& dfile)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->store(dfile, 0);
}

OFCondition SomiDcmScuW::createUPS(std::string& uid, DcmDataset& workitem)
{
    if (!m_scu)
        return EC_IllegalCall;

    OFCondition cond = m_scu->createUPS(uid, workitem);
    if (cond.good())
        m_getLastAffectedSOPInstanceUID = uid;

    return cond;
}

OFCondition SomiDcmScuW::updateUPS(const std::string& uid, DcmDataset& items)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->updateUPS(uid, items);
}

OFCondition SomiDcmScuW::getUPS(const std::string& uid, DcmDataset& result)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->getUPS(uid, result);
}


OFCondition SomiDcmScuW::deleteUPS(const std::string& uid)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->deleteUPS(uid);
}

DIC_US SomiDcmScuW::getLastStatusCode() const
{
    if (!m_scu)
        return 0;

    return m_scu->getLastStatusCode();
}

std::string SomiDcmScuW::getLastAffectedSOPInstanceUID() const
{
    return m_getLastAffectedSOPInstanceUID;
}

class SomiDcmFindSCUPerlCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    SomiDcmFindSCUPerlCallback(std::list<DcmDataset*>& outlist, int cancelAfterNResponses)
    : cancelAfterNResponses_(cancelAfterNResponses)
    {
        m_outlist = &outlist;
    }

    /// destructor
    virtual ~SomiDcmFindSCUPerlCallback()
    {
    }

    virtual void callback(T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers)
    {
        /* dump delimiter */
        _somiLOG_INFO("---------------------------");

        /* dump response number */
        _somiVLOG_INFO("Find Response: %d (%s)", responseCount, DU_cfindStatusString(rsp->DimseStatus));

        if (debugLevelVerbosity())
        {
            /* dump data set which was received */
            std::stringstream stream;
            stream << DcmObject::PrintHelper(*responseIdentifiers);
            _somiLOG_DEBUG(stream.str());
        }

        if (m_outlist && responseIdentifiers)
        {
            m_outlist->push_back(new DcmDataset(*responseIdentifiers));
        }

        /* should we send a cancel back ?? */
        if (cancelAfterNResponses_ > 0)
        {
            if (cancelAfterNResponses_ == responseCount)
            {
                _somiVLOG_INFO("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
                OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
                if (cond.bad())
                {
                    std::string temp_str;
                    _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                }
            }
            else if (cancelAfterNResponses_ < (responseCount - 10))
            {
                // wtf? c-find-cancel was ignored
                ASC_dropAssociation(assoc_);
            }
        }
    }

private:
    /// if non-negative, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
    int cancelAfterNResponses_;
    std::list<DcmDataset*>* m_outlist;
};

OFCondition SomiDcmScuW::findWorklist(DcmDataset& request, std::list<DcmDataset*>& result)
{
    if (!m_scu)
        return EC_IllegalCall;

    SomiDcmFindSCUPerlCallback cbfindWorklistCallback(result, 0);
    chainLog(&cbfindWorklistCallback);

    return m_scu->findSCU(
        request, UID_FINDModalityWorklistInformationModel, DIMSE_PRIORITY_LOW, 0, NULL, &cbfindWorklistCallback);
}

OFCondition SomiDcmScuW::findUPS(DcmDataset& request, std::list<DcmDataset*>& result)
{
    if (!m_scu)
        return EC_IllegalCall;

    SomiDcmFindSCUPerlCallback cbfindWorklistCallback(result, 0);
    chainLog(&cbfindWorklistCallback);

    return m_scu->findSCU(request, UID_UnifiedProcedureStepPullSOPClass, DIMSE_PRIORITY_LOW, 0, NULL, &cbfindWorklistCallback);
}

// root is STUDY for Study Root Model, PATIENT for Patient Root Model
OFCondition SomiDcmScuW::find(const std::string& root, DcmDataset& request, std::list<DcmDataset*>& result)
{
    if (!m_scu)
        return EC_IllegalCall;

    std::string uid;

    if (root == "PATIENT")
    {
        uid = UID_FINDPatientRootQueryRetrieveInformationModel;
    }
    else if (root == "STUDY")
    {
        uid = UID_FINDStudyRootQueryRetrieveInformationModel;
    }
    else if (root == "WORKLIST")
    {
        uid = UID_FINDModalityWorklistInformationModel;
    }
    else
        return EC_IllegalParameter;

    SomiDcmFindSCUPerlCallback cbfindCallback(result, 0);
    chainLog(&cbfindCallback);

    return m_scu->findSCU(request, uid.c_str(), DIMSE_PRIORITY_LOW, 0, NULL, &cbfindCallback);
}

OFCondition SomiDcmScuW::nreportRQ(const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    unsigned int eventTypeID,
    DcmDataset& dset,
    unsigned int& DimseStatus)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->nreportSCU(SOPClassUID, SOPInstanceUID, eventTypeID, &dset, DimseStatus);
}

OFCondition SomiDcmScuW::nactionRQ(const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    unsigned int actionTypeID,
    DcmDataset& dset,
    unsigned int& DimseStatus)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->nactionSCU(SOPClassUID, SOPInstanceUID, actionTypeID, &dset, DimseStatus);
}

OFCondition SomiDcmScuW::commitRQ(bool asyncMode,
    DcmDataset* rqDataset,
    std::function<void(const T_DIMSE_N_ActionRSP& response, DcmDataset* rspDataset, DcmDataset* statusDetail)>
        nactionRSPHandler,
    std::function<void(const T_DIMSE_N_EventReportRQ& request, DcmDataset* rqDataset, DcmDataset* statusDetail)>
        nreportRQHandler)
{
    if (!m_scu)
        return EC_IllegalCall;

    return m_scu->commitSCU(asyncMode, rqDataset, nactionRSPHandler, nreportRQHandler);
}
