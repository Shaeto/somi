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

#include <somi/api/sendow.h>
#include <somi/globals.h>
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/storages.h>
#include <somi/utils/strutil.h>
#include <somi/dicom/uid/list.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <somi/dicom/scu.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <cstdlib>
#include <exception>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json/value.h"

namespace somi
{
namespace api
{

using namespace std::literals::string_view_literals;

static const char* deAllKnownSCPSOPClasses[] = {
    // We will include all known storage classes from dcmAllStorageSOPClassUIDs
    // exclude for now, UID_MediaStorageDirectoryStorage,

    // Query/Retrieve
    UID_FINDPatientRootQueryRetrieveInformationModel,
    UID_MOVEPatientRootQueryRetrieveInformationModel,
    UID_GETPatientRootQueryRetrieveInformationModel,
    UID_FINDStudyRootQueryRetrieveInformationModel,
    UID_MOVEStudyRootQueryRetrieveInformationModel,
    UID_GETStudyRootQueryRetrieveInformationModel,
    UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel,
    UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel,
    UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel,
    UID_MOVECompositeInstanceRootRetrieve,
    UID_GETCompositeInstanceRootRetrieve,
    UID_GETCompositeInstanceRetrieveWithoutBulkData,

    // Worklist
    UID_FINDModalityWorklistInformationModel,

    // General Purpose Worklist
    UID_RETIRED_FINDGeneralPurposeWorklistInformationModel,
    UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass,
    UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass,
    UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass,

    // MPPS
    UID_ModalityPerformedProcedureStepSOPClass,
    UID_ModalityPerformedProcedureStepRetrieveSOPClass,
    UID_ModalityPerformedProcedureStepNotificationSOPClass,

    // Radiotherapy Treatment Delivery
    UID_RTConventionalMachineVerification,
    UID_RTIonMachineVerification,

    // Unified Worklist and Procedure Step
    UID_UnifiedWorklistAndProcedureStepServiceClass,
    UID_UnifiedProcedureStepPushSOPClass,
    UID_UnifiedProcedureStepWatchSOPClass,
    UID_UnifiedProcedureStepPullSOPClass,
    UID_UnifiedProcedureStepEventSOPClass,

    // Storage Commitment
    UID_StorageCommitmentPushModelSOPClass,
    UID_StorageCommitmentPushModelSOPInstance,
    UID_RETIRED_StorageCommitmentPullModelSOPClass,

    // Hanging Protocols
    UID_HangingProtocolStorage,
    UID_FINDHangingProtocolInformationModel,
    UID_MOVEHangingProtocolInformationModel,

    // Relevant Patient Information Query
    UID_GeneralRelevantPatientInformationQuery,
    UID_BreastImagingRelevantPatientInformationQuery,
    UID_CardiacRelevantPatientInformationQuery,

    // Color Palette Storage and Query/Retrieve
    UID_ColorPaletteStorage,
    UID_FINDColorPaletteInformationModel,
    UID_MOVEColorPaletteInformationModel,
    UID_GETColorPaletteInformationModel,

    // Implant Template Query/Retrieve
    UID_FINDGenericImplantTemplateInformationModel,
    UID_MOVEGenericImplantTemplateInformationModel,
    UID_GETGenericImplantTemplateInformationModel,
    UID_FINDImplantAssemblyTemplateInformationModel,
    UID_MOVEImplantAssemblyTemplateInformationModel,
    UID_GETImplantAssemblyTemplateInformationModel,
    UID_FINDImplantTemplateGroupInformationModel,
    UID_MOVEImplantTemplateGroupInformationModel,
    UID_GETImplantTemplateGroupInformationModel,

    // Print Management
    UID_BasicFilmSessionSOPClass,
    UID_BasicFilmBoxSOPClass,
    UID_BasicGrayscaleImageBoxSOPClass,
    UID_BasicColorImageBoxSOPClass,
    UID_RETIRED_ReferencedImageBoxSOPClass,
    UID_BasicGrayscalePrintManagementMetaSOPClass,
    UID_RETIRED_ReferencedGrayscalePrintManagementMetaSOPClass,
    UID_PrintJobSOPClass,
    UID_BasicAnnotationBoxSOPClass,
    UID_PrinterSOPClass,
    UID_PrinterConfigurationRetrievalSOPClass,
    UID_PrinterSOPInstance,
    UID_PrinterConfigurationRetrievalSOPInstance,
    UID_BasicColorPrintManagementMetaSOPClass,
    UID_RETIRED_ReferencedColorPrintManagementMetaSOPClass,
    UID_VOILUTBoxSOPClass,
    UID_PresentationLUTSOPClass,
    UID_RETIRED_ImageOverlayBoxSOPClass,
    UID_RETIRED_BasicPrintImageOverlayBoxSOPClass,
    UID_RETIRED_PrintQueueSOPInstance,
    UID_RETIRED_PrintQueueManagementSOPClass,
    UID_RETIRED_PullPrintRequestSOPClass,
    UID_RETIRED_PullStoredPrintManagementMetaSOPClass,

    // Detached Management
    UID_RETIRED_DetachedPatientManagementSOPClass,
    UID_RETIRED_DetachedPatientManagementMetaSOPClass,
    UID_RETIRED_DetachedVisitManagementSOPClass,
    UID_RETIRED_DetachedStudyManagementSOPClass,
    UID_RETIRED_DetachedResultsManagementSOPClass,
    UID_RETIRED_DetachedResultsManagementMetaSOPClass,
    UID_RETIRED_DetachedStudyManagementMetaSOPClass,
    UID_RETIRED_DetachedInterpretationManagementSOPClass,

    // Procedure Log
    UID_ProceduralEventLoggingSOPClass,

    // Substance Administration
    UID_SubstanceAdministrationLoggingSOPClass,
    UID_ProductCharacteristicsQuerySOPClass,
    UID_SubstanceApprovalQuerySOPClass,

    // Media Creation
    UID_MediaCreationManagementSOPClass,

    // SOP Class Relationship Negotiation
    UID_StorageServiceClass,

    // Instance Availability Notification
    UID_InstanceAvailabilityNotificationSOPClass,

    // Application Hosting
    UID_NativeDICOMModel,
    UID_AbstractMultiDimensionalImageModel,

    // Communication of Display Parameters
    UID_DisplaySystemSOPClass,

    // Other
    // remove of we will send a duplicate request, UID_VerificationSOPClass,
    UID_RETIRED_BasicStudyContentNotificationSOPClass,
    UID_RETIRED_StudyComponentManagementSOPClass,

    // Coding Schemes
    UID_DICOMControlledTerminologyCodingScheme,
    UID_DICOMUIDRegistryCodingScheme,

    // Private SOP Class UID used to shutdown external network applications
    UID_PrivateShutdownSOPClass,

    /* Supplement 74 Frozen Draft (October 2007) */
    UID_DRAFT_RTConventionalMachineVerification,
    UID_DRAFT_RTIonMachineVerification,

    // Supplement 96 Frozen Draft (October 2007), also part of DICOM 2008 and 2009
    UID_DRAFT_UnifiedWorklistAndProcedureStepServiceClass,
    UID_DRAFT_UnifiedProcedureStepPushSOPClass,
    UID_DRAFT_UnifiedProcedureStepWatchSOPClass,
    UID_DRAFT_UnifiedProcedureStepPullSOPClass,
    UID_DRAFT_UnifiedProcedureStepEventSOPClass,
    NULL
};

const int numberOfDeAllKnownSCPSOPClasses = OFstatic_cast(int, sizeof(deAllKnownSCPSOPClasses) / sizeof(const char*) - 1);

bool SomiWebSendowHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("dimse/send error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

void SomiWebSendowHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

// parse params
// /api/router/aets/{name}/dimse/studies/{uid:study_uid}/send/{ae:called_ae}?calling_ae={ae:calling_ae},prority={priority}
// /api/router/storages/{name}/dimse/studies/{uid:study_uid}/send/{ae:called_ae}?calling_ae={ae:calling_ae},prority={priority}

bool SomiWebSendowHandler::parseParameters(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, deWebSendowParams& params)
{
    params.cmd = req.param("cmd");

    std::string ae = req.param("ae");
    if (!ae.empty())
    {
        std::vector<std::string> re = somi::strutil::split(ae, ":");
        if (re.size())
        {
            params.local_ae = re[0];
            std::string host = re.size() >= 3 ? re[1] : "*";
            std::string port = re.size() >= 3 ? re[2] : (re.size() == 2 ? re[1] : "0");

            {
                bool found = getAES()->getLocalAEManager()->findEntry(
                    somi::net::Address(somi::net::Scheme::Type::any, somi::net::Host(host), port, params.local_ae),
                    [&params]([[maybe_unused]] const auto& index, const auto& entry)
                    {
                        params.storage_name = entry.name;
                    });
                if (!found)
                {
                    reportError(rsp, 404, "local device [" + ae + "] not found");
                    return false;
                }
            }
        }
    }
    else
    {
        params.storage_name = req.param("storage");
    }

    params.study_uid = req.param("study");

    std::string called_ae = req.param("called_ae");
    if (!called_ae.empty())
    {
        std::vector<std::string> re = somi::strutil::split(called_ae, ":");
        if (re.size())
        {
            std::string remote_ae = re[0];
            std::string remote_host = re.size() >= 3 ? re[1] : "";
            std::string remote_port = re.size() >= 3 ? re[2] : (re.size() == 2 ? re[1] : "0");

            getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                somi::net::Address(somi::net::Scheme::Type::any, remote_host, remote_port, remote_ae),
                [&params](const auto&, const auto& entry)
                {
                    params.remote_uid = entry.uid;
                    params.remote_address = entry.address;
                    params.secured = entry.address.isSecure();
                });
        }
    }

    std::string priority;
    req.param("priority", priority);
    params.priority = std::atoi(priority.c_str());

    std::string calling_ae;
    req.param("calling_ae", calling_ae);
    if (!calling_ae.empty())
    {
        params.local_ae = calling_ae;
    }

    std::string timeout;
    params.timeout = req.param("timeout", timeout) ? static_cast<unsigned int>(std::atoi(priority.c_str()))
                                                   : getAES()->get_aeDefaultTimeout();

    return true;
}

// internal API dispatchers
// HTTP POST - validate request path and route it to the called resource handler

// /api/router/aets/{name}/dimse/studies/{uid:study_uid}/send/{ae:called_ae}?calling_ae={ae:calling_ae},prority={priority}
// /api/router/storages/{name}/dimse/studies/{uid:study_uid}/send/{ae:called_ae}?calling_ae={ae:calling_ae},prority={priority}

bool SomiWebSendowHandler::waPost([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    deWebSendowParams params;

    if (!parseParameters(req, rsp, params))
    {
        return false;
    }

    if (params.remote_uid.empty())
    {
        reportError(rsp, 404, "remote device [" + params.remote_address.toString() + "] not found");
        return true;
    }

    auto storage = getStorageManager()->getStorageByName(params.storage_name);
    if (!storage)
    {
        reportError(rsp, 404, "storage [" + params.storage_name + "] not found");
        return true;
    }

    SomiStorageStudy* study = storage->getStudy(params.study_uid, true);
    if (!study)
    {
        reportError(rsp, 404, "Study [" + params.storage_name + ":" + params.study_uid + "] not found");
        return true;
    }
    SomiStorageItemLocker lockStudy(study, true, true, true);

    OFDateTime dateTime;
    std::string logUid;

    dateTime.setCurrentDateTime();
    dateTime.getISOFormattedDateTime(logUid, true, true, true, true, true);

    if (!study->sendStudy("log " + logUid, params.remote_uid, params.remote_address, params.priority))
    {
        reportError(rsp, 400, "Failed to send study [" + params.storage_name + ":" + params.study_uid + "]");
        return true;
    }

    rsp.status_code(204);  // No content code
    rsp.reply(""sv);

    return true;
}

// GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/checkscu
// GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/cecho
bool SomiWebSendowHandler::waGet([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    deWebSendowParams params;

    if (!parseParameters(req, rsp, params))
    {
        return false;
    }

    if (params.cmd == "checkscu")
    {
        return getCheckSCU(params, rsp);
    }
    else if (params.cmd == "cecho")
    {
        return getCEcho(params, rsp);
    }

    Json::Value rsp_json;
    rsp_json["error"] = "dimse unknown cmd";
    rsp.status_code(400);
    rsp.replyJson(rsp_json);

    return true;
}

// GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/checkscu
bool SomiWebSendowHandler::getCheckSCU(const deWebSendowParams& params, somi::web::HTTPResponse& rsp)
{
    if (params.remote_uid.empty())
    {
        reportError(rsp, 404, "remote device [" + params.remote_address.toString() + "] not found");
        return true;
    }


    Json::Value rsp_json;

    try
    {
        // check verification
        OFCondition cond = checkSOP(params, UID_VerificationSOPClass, rsp_json, &rsp_json);
        if (cond.good())
        {
            int countSOPClasses = 0;
            // first iterate all known storage sop classes
            for (int i = 0; i < numberOfDcmAllStorageSOPClassUIDs; i++, countSOPClasses++)
            {
                checkSOP(params, std::string(dcmAllStorageSOPClassUIDs[i]), rsp_json);
            }

            // now we must iterate non storage service classes
            for (int i = 0; i < numberOfDeAllKnownSCPSOPClasses; i++, countSOPClasses++)
            {
                checkSOP(params, std::string(deAllKnownSCPSOPClasses[i]), rsp_json);
            }
            rsp.status_code(200);
        }
        else
        {
            rsp_json.clear();
            rsp_json["error"] = cond.text();
            _somiVLOG_WARN("checkscu error [%s]", cond.text());
            rsp.status_code(400);
        }
    }
    catch (std::exception& e)
    {
        rsp_json.clear();
        rsp_json["error"] = e.what();
        _somiVLOG_WARN("checkscu error [%s]", e.what());
        rsp.status_code(400);
    }

    rsp.replyJson(rsp_json);

    return true;
}

// GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/checkscu
bool SomiWebSendowHandler::getCEcho(const deWebSendowParams& params, somi::web::HTTPResponse& rsp)
{
    Json::Value rsp_json;

    try
    {
        // check verification
        OFCondition cond = checkSOP(params, UID_VerificationSOPClass, rsp_json, &rsp_json);
        if (cond.good())
        {
            rsp.status_code(200);
        }
        else
        {
            rsp_json.clear();
            rsp_json["error"] = cond.text();
            _somiVLOG_WARN("c-echo error [%s]", cond.text());
            rsp.status_code(400);
        }
    }
    catch (std::exception& e)
    {
        rsp_json.clear();
        rsp_json["error"] = e.what();
        _somiVLOG_WARN("c-echo error [%s]", e.what());
        rsp.status_code(400);
    }

    rsp.replyJson(rsp_json);

    return true;
}


OFCondition SomiWebSendowHandler::createAndOpenSCU(const deWebSendowParams& params, std::unique_ptr<somi::dicom::scu>& scu)
{
    return getAES()->getRemoteAEManager()->openSCU(SomiAeRemoteManager::MatchType::kFull,
        somi::net::Address(somi::net::Scheme::Type::any, somi::net::Host("*"), somi::net::Port("*"), params.local_ae),
        params.remote_address,
        scu,
        params.timeout);
}

OFCondition SomiWebSendowHandler::checkSOP(const SomiWebSendowHandler::deWebSendowParams& params,
    const std::string& sopClassUID,
    Json::Value& jsonSOP,
    Json::Value* jsonParams /*= nullptr*/)
{
    std::unique_ptr<somi::dicom::scu> scu;
    OFCondition cond = createAndOpenSCU(params, scu);
    if (cond.bad())
        return cond;

    cond = scu->createAssociation();
    if (cond.bad())
        return cond;

    for (const auto& syntax_uid : somi::dicom::AllTransferSyntaxes())
    {
        cond = scu->addPresentationContext(sopClassUID, { syntax_uid }, false);
        if (cond.bad())
            break;
    }

    if (cond.bad())
        return cond;

    cond = scu->requestAssociation();
    if (cond.good() || cond == DIMSE_NOVALIDPRESENTATIONCONTEXTID)
    {
        Json::Value jsonSyntaxes = Json::arrayValue;

        for (const auto& syntax_uid : somi::dicom::AllTransferSyntaxes())
        {
            if (scu->findAcceptedPresentationContextID(sopClassUID, syntax_uid.c_str()) != 0)
            {
                jsonSyntaxes.append(syntax_uid);
            }
        }

        jsonSOP[sopClassUID] = std::move(jsonSyntaxes);

        if (jsonParams)
        {
            (*jsonParams)["pdu_size"] = scu->getTheirMaxPDUReceiveSize();
            (*jsonParams)["versionName"] = scu->getTheirImplementationVersionName();
            (*jsonParams)["classUID"] = scu->getTheirImplementationClassUID();
            (*jsonParams)["applicationContextName"] = scu->getApplicationContextName();
            (*jsonParams)["respondingAPTitle"] = scu->getRespondingAPTitle();
        }

        cond = EC_Normal;
    }

    return cond;
}

}
}