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

#include <somi/dcmscucheckengine.h>

deAeSOPClassManager* getSOPClassManager()
{
    static deAeSOPClassManager sopClassManager(false);

    return &sopClassManager;
}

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


// subclass to get protected params
class _getParamDcmSCU : public SomiDcmDicomSCU
{
public:
#ifdef WITH_OPENSSL
    _getParamDcmSCU(const std::string& defaultDHFile) : SomiDcmDicomSCU(defaultDHFile)
    {
    }
#else
    _getParamDcmSCU()
    {
    }
#endif

    T_ASC_Parameters* getParams() const
    {
        return m_params;
    }
};

OFCondition SomiScuCheckEngine::_checkSOP(const char* sop, bool getparams /*= false*/)
{
    // In case of no supported transfer syntaxes add empty string -> in out then will be empty array []
    sopClasses[sop].push_back("");

    auto scu = std::make_unique<_getParamDcmSCU>(getDefaultDHFile());

    if (g_somiLog)
        scu->setLogStorage(g_somiLog);

    OFCondition cond = scu->open(somi::net::Address(_localAE, ""),
        somi::net::Address(somi::net::Scheme::Type::any, _dstAE, _dstHost, _dstPort),
        _timeout,
        ASC_MAXIMUMPDUSIZE,
        0,
        0,
        "",
        ""
#ifdef WITH_OPENSSL
        ,
        _tlsProfile,
        &_additionalCipherSuites,
        &_trustedCertificateFiles,
        &_trustedCertificateDirs,
        _dhparam.c_str(),
        _passwd.c_str(),
        _privateKeyFile.c_str(),
        _certificateFile.c_str(),
        _certVerification
#endif
    );

    if (cond.bad())
        return cond;

    cond = scu->createAssociation();
    if (cond.bad())
        return cond;

    DcmXfer xfer(EXS_Unknown);

    T_ASC_PresentationContextID context_pid = 1;

    for (int i = 0; (xfer = (E_TransferSyntax) i).getXfer() != EXS_Unknown; i++, context_pid += 2)
    {
        std::string xferID = xfer.getXferID();
        if (xferID.length())
        {
            const char* transferSyntaxes[] = { xferID.c_str(), NULL };

            cond = ASC_addPresentationContext(scu->getParams(), context_pid, sop, transferSyntaxes, 1, ASC_SC_ROLE_DEFAULT);

            if (cond.bad())
                break;
        }
    }

    if (cond.bad())
        return cond;

    cond = scu->requestAssociation();
    if (cond.good() || cond == DIMSE_NOVALIDPRESENTATIONCONTEXTID)
    {
        for (int i = 0; (xfer = (E_TransferSyntax) i).getXfer() != EXS_Unknown; i++)
        {
            if (scu->findAcceptedPresentationContextID(sop, xfer.getXferID()) != 0)
            {
                sopClasses[sop].push_back(xfer.getXferID());
            }
        }

        if (getparams)
        {
            pdu_size = scu->getParams()->theirMaxPDUReceiveSize;
            versionName = scu->getParams()->theirImplementationVersionName;
            classUID = scu->getParams()->theirImplementationClassUID;
            applicationContextName = scu->getParams()->DULparams.applicationContextName;
            respondingAPTitle = scu->getParams()->DULparams.respondingAPTitle;
        }

        cond = EC_Normal;
    }
    else
    {
        // fprintf(stderr, "%s failed! %s\n%s\n", sop, cond.text(), contextParams.toString().c_str());
    }

    return cond;
}

OFCondition SomiScuCheckEngine::Run()
{
    onStart();

    // clear data
    _stop = false;
    sopClasses.clear();
    pdu_size = 0;

    int numAllClasses = numberOfDcmAllStorageSOPClassUIDs + numberOfDeAllKnownSCPSOPClasses;
    int countSOPClasses = 0;

    // check verification
    lastCond = _checkSOP(UID_VerificationSOPClass, true);
    if (lastCond.good())
    {
        onProgress(1);
        if (_stop)
            return EC_Normal;
        // first iterate all known storage sop classes
        for (int i = 0; i < numberOfDcmAllStorageSOPClassUIDs; i++, countSOPClasses++)
        {
            OFCondition cond = _checkSOP(dcmAllStorageSOPClassUIDs[i]);
            if (cond.bad())
            {
                // OFLOG_WARN(somiLogger, "check SOP [" << std::string (dcmAllStorageSOPClassUIDs[i]) << "] err " <<
                // cond.text()); break;
            }

            onProgress((countSOPClasses + 1) * 100 / (numAllClasses + 1));
            if (_stop)
                break;
        }
        if (!_stop)
        {
            // now we must iterate non storage service classes
            for (int i = 0; i < numberOfDeAllKnownSCPSOPClasses; i++, countSOPClasses++)
            {
                OFCondition cond = _checkSOP(deAllKnownSCPSOPClasses[i]);
                if (cond.bad())
                {
                    // OFLOG_WARN(somiLogger, "check SOP [" << std::string (deAllKnownSCPSOPClasses[i]) << "] err " <<
                    // cond.text()); break;
                }

                onProgress((countSOPClasses + 1) * 100 / (numAllClasses + 1));
                if (_stop)
                    break;
            }
        }
    }

    onStop();
    return lastCond;
}

std::string EscapeStr(const char* str)
{
    std::string s;

    size_t n = strlen(str);
    s.reserve(n);

    for (size_t i = 0; i < n; i++)
    {
        char c = str[i];

        if ((c == '"') || (c == '\\') || (c == '/'))
        {
            s += "\\";
            s += c;
        }
        else if (c == '\b')
        {
            s += "\\b";
        }
        else if (c == '\f')
        {
            s += "\\f";
        }
        else if (c == '\n')
        {
            s += "\\n";
        }
        else if (c == '\r')
        {
            s += "\\r";
        }
        else if (c == '\t')
        {
            s += "\\t";
        }
        else
        {
            s += c;
        }
    }

    return s;
}

void addJSONParam(std::string& json, const char* name, const char* value)
{
    if (name && name[0] && value && value[0])
    {
        char tmp[1024];
        sprintf(tmp, "\"%s\": \"%s\",\n", name, EscapeStr(value).c_str());
        json += tmp;
    }
}

void addJSONParam(std::string& json, const char* name, int value)
{
    if (name && name[0])
    {
        char tmp[1024];
        sprintf(tmp, "\"%s\": %d,\n", name, value);
        json += tmp;
    }
}

void SomiScuCheckEngine::getJSON(std::string& json) const
{
    json = "{\n";

    // Status
    addJSONParam(json, "status", lastCond.code());
    if (lastCond.bad())
    {
        addJSONParam(json, "status_message", lastCond.text());
    }

    // Common params
    addJSONParam(json, "class_UID", classUID.c_str());
    addJSONParam(json, "version_name", versionName.c_str());
    addJSONParam(json, "pdu_size", pdu_size);
    addJSONParam(json, "applicationContextName", applicationContextName.c_str());
    addJSONParam(json, "respondingAPTitle", respondingAPTitle.c_str());

    // SOP classes
    for (tMapSOPClasses::const_iterator iter = sopClasses.begin(); iter != sopClasses.end(); ++iter)
    {
        json += "\"";
        json += iter->first.c_str();
        json += "\": [";
        size_t num = 0;
        for (tListTransferSyntaxes::const_iterator iter1 = iter->second.begin(); iter1 != iter->second.end(); ++iter1)
        {
            ++num;
            if (iter1->c_str() && iter1->c_str()[0])
            {
                json += "\"";
                json += EscapeStr(iter1->c_str());
                json += "\"";
                if (num < iter->second.size())
                    json += ", ";
            }
        }

        json += "],\n";
    }

    // remove last ',\n';
    json.resize(json.length() - 2);

    json += "\n}\n";
}
