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

#include <stdio.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/oflog/logger.h>
#include <dcmtk/oflog/loglevel.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/ofstream.h>
#include <dcmtk/ofstd/oftypes.h>
#include <string.h>
#include <time.h>
#include <somi/logger/library.h>
#include <somi/net/address.h>
#include <somi/utils/random.h>

#ifdef HAVE_WINSOCK_H
#include <winsock.h>
#endif

#ifdef HAVE_GUSI_H
#include <GUSI.h>
#endif

#ifdef _MSC_VER
#ifdef _DEBUG
#include <conio.h>
#endif
#endif

#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmdata/cmdlnarg.h>
#include <dcmtk/dcmtls/tlsopt.h>
#include <somi/logfactory.h>
#include <somi/classes.h>
#include <somi/dicom/scu.h>
#include <somi/dicom/uid/list.h>
#include <somi/global_path.h>

#ifdef WITH_OPENSSL
#include <openssl/opensslv.h>
#endif

#include <memory>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2014"

#define SOMI_CONSOLE_APPLICATION "dcmscucheck"
#define SOMI_CONSOLE_DESCRIPTION "Novsys Network Device Validator"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);
;

#define SHORTCOL 4
#define LONGCOL 21

#define SOMI_SCUCHECK_LOG "dcmscucheck"

SomiAeSOPClassManager* getSOPClassManager()
{
    static SomiAeSOPClassManager sopClassManager;

    return &sopClassManager;
}

OFLogger somiGetLogger()
{
    return somiLogger;
}

SomiLogStorageFactory* getLogStorageFactory()
{
    return somi::log::getFactory();
}

#ifdef HAVE_EMPTY_ARGC_ARGV

#include <dcmtk/ofstd/ofstream.h>

static void prepareCmdLineArgs(int& argc, char* argv[], const char* progname)
{
    const int bufsize = 2024;
    char buf[bufsize];
    char arg[1024];

    argv[0] = new char[strlen(progname) + 1];
    strcpy(argv[0], progname);
    argc = 1;

    ofConsole.lockCout() << "CmdLineArgs-> ";
    ofConsole.unlockCout();
    cin.getline(buf, bufsize);

    istringstream is(buf);

    arg[0] = '\0';
    while (is.good())
    {
        is >> arg;
        if (strlen(arg) > 0)
        {
            argv[argc] = new char[strlen(arg) + 1];
            strcpy(argv[argc], arg);
            argc++;
        }
        arg[0] = '\0';
    }
}

#endif

static constexpr auto deAllKnownSCPSOPClasses = std::to_array<std::string_view>({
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
});

#include <list>
#include <map>
#include <string>

class SomiScuCheckEngine
{
    [[maybe_unused]] const char* _localAE;
    [[maybe_unused]] const char* _dstAE;
    [[maybe_unused]] const char* _dstHost;
    [[maybe_unused]] unsigned int _dstPort;
    [[maybe_unused]] Uint32 _timeout;
    bool _stop;
    [[maybe_unused]] bool _onlyVerification;

    OFCondition _checkSOP(const std::string& sopClassUID, bool getparams = false);

protected:
    typedef STD_NAMESPACE list<STD_NAMESPACE string> tListTransferSyntaxes;
    typedef STD_NAMESPACE map<STD_NAMESPACE string, tListTransferSyntaxes> tMapSOPClasses;

    tMapSOPClasses sopClasses;
    unsigned int pdu_size;
    std::string classUID;
    std::string versionName;
    std::string applicationContextName;
    std::string respondingAPTitle;
    OFCondition lastCond;

public:
    SomiScuCheckEngine(const char* localAE, const char* dstAE, const char* dstHost, unsigned int dstPort, Uint32 timeout)
    : _localAE(localAE)
    , _dstAE(dstAE)
    , _dstHost(dstHost)
    , _dstPort(dstPort)
    , _timeout(timeout)
    , _stop(false)
    , _onlyVerification(true)
    , pdu_size(0)
    {
    }

    virtual ~SomiScuCheckEngine()
    {
    }

    OFCondition Run();
    void ForceStop()
    {
        _stop = true;
    }

    virtual void onStart()
    {
    }
    virtual void onProgress([[maybe_unused]] size_t percent)
    {
    }
    virtual void onStop()
    {
    }

    void getJSON(std::string& json) const;
};

OFCondition SomiScuCheckEngine::_checkSOP(const std::string& sopClassUID, bool getparams /*= false*/)
{
    // In case of no supported transfer syntaxes add empty string -> in out then will be empty array []
    sopClasses[sopClassUID].push_back("");

    somi::dicom::scu_context ctx(getWorkPath());

    std::unique_ptr<somi::dicom::scu> scu
        = somi::dicom::scu::createSCU(somi::net::Scheme::Type::dicom, SomiLogger(), std::move(ctx));
    if (scu == nullptr)
        return EC_MemoryExhausted;

#if 0
    OFCondition cond = scu->open(somi::net::Address(_localAE, ""),
        somi::net::Address(somi::net::Scheme::Type::any, _dstAE, _dstHost, _dstPort),
        _timeout,
        ASC_MAXIMUMPDUSIZE,
        0,
        0
    );
#endif

    OFCondition cond = scu->createAssociation();
    if (cond.bad())
        return cond;

    for (const auto& syntax_uid : somi::dicom::AllTransferSyntaxes())
    {
        scu->addPresentationContext(sopClassUID, { syntax_uid }, false);
#if 0
        cond = scu->addPresentationContext(sopClassUID, { syntax_uid }, false);
        if (cond.bad())
            break;
#endif
    }

    cond = scu->requestAssociation();
    if (cond.good() || cond == DIMSE_NOVALIDPRESENTATIONCONTEXTID)
    {
        for (const auto& syntax_uid : somi::dicom::AllTransferSyntaxes())
        {
            if (scu->findAcceptedPresentationContextID(sopClassUID, syntax_uid.c_str()) != 0)
            {
                sopClasses[sopClassUID].push_back(syntax_uid);
            }
        }

        if (getparams)
        {
            pdu_size = scu->getTheirMaxPDUReceiveSize();
            versionName = scu->getTheirImplementationVersionName();
            classUID = scu->getTheirImplementationClassUID();
            applicationContextName = scu->getApplicationContextName();
            respondingAPTitle = scu->getRespondingAPTitle();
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

    size_t numAllClasses = static_cast<size_t>(numberOfDcmAllStorageSOPClassUIDs) + deAllKnownSCPSOPClasses.size();

    // check verification
    lastCond = _checkSOP(UID_VerificationSOPClass, true);
    if (lastCond.good())
    {
        onProgress(1);
        if (_stop)
            return EC_Normal;

        size_t countSOPClasses = 0;
        // first iterate all known storage sop classes
        for (size_t i = 0; i < static_cast<size_t>(numberOfDcmAllStorageSOPClassUIDs); i++, countSOPClasses++)
        {
            OFCondition cond = _checkSOP(std::string(dcmAllStorageSOPClassUIDs[i]));
            if (cond.bad())
            {
                OFLOG_WARN(somiLogger, "check SOP [" << std::string(dcmAllStorageSOPClassUIDs[i]) << "] err " << cond.text());
                // break;
            }

            onProgress((countSOPClasses + 1) * 100 / (numAllClasses + 1));
            if (_stop)
                break;
        }
        if (!_stop)
        {
            // now we must iterate non storage service classes
            for (size_t i = 0; i < deAllKnownSCPSOPClasses.size(); i++, countSOPClasses++)
            {
                OFCondition cond = _checkSOP(std::string(deAllKnownSCPSOPClasses[i]));
                if (cond.bad())
                {
                    OFLOG_WARN(somiLogger, "check SOP [" << std::string(deAllKnownSCPSOPClasses[i]) << "] err " << cond.text());
                    // break;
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
    addJSONParam(json, "pdu_size", static_cast<int>(pdu_size));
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

int main(int argc, char* argv[])
{
    somi::init_legacy_rand();

    // Set but never use
    // bool           opt_verbose = false;
    // bool           opt_debug = false;
    unsigned int opt_exec_timeout = 5;

    std::string opt_dstAE;
    std::string opt_dstHost;
    OFCmdUnsignedInt opt_dstPort = 104;
    std::string opt_localAE = "dcmscucheck";
    OFCmdString opt_basepath;

    // bool            opt_secureConnection = false; /* default: no secure connection */
    DcmTLSOptions tlsOptions(NET_REQUESTOR);

    int app_result = 0;
    // bool forcePixelData = false;

    OFStandard::initializeNetwork();
#ifdef WITH_OPENSSL
    DcmTLSTransportLayer::initializeOpenSSL();
#endif

    if (!somi::log::Init("", getLogsPath(), SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF, "somiscucheck", false))
    {
        std::cerr << "Failed to initialize log engine!" << std::endl;
        return -1;
    }

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("peer", "hostname of DICOM peer");
    cmd.addParam("port", "tcp/ip port number of peer");
    cmd.addParam("aetitle", "called AE title");

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);

        OFLog::addOptions(cmd);
    }

    cmd.addGroup("network parameters:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--timeout", "+t", 1, "[s]econds integer (default: 5)", "set network timeout");

        cmd.addSubGroup("application entity titles:");
        std::string opt1 = "set my calling AE title (default: ";
        opt1 += opt_localAE;
        opt1 += ")";
        cmd.addOption("--aetitle", "-aet", 1, "[a]etitle: string", opt1.c_str());
    }

    cmd.addGroup("local database options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--basepath",
            "-dbp",
            1,
            "base path for config files, database, etc",
            "set base path for config files, database, etc");
    }

    // add TLS specific command line options if (and only if) we are compiling with OpenSSL
    tlsOptions.addTLSCommandlineOptions(cmd);

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, SOMI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv, OFCommandLine::PF_ExpandWildcards))
    {
        /* check exclusive options first */
        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                app.printHeader(true /*print host identifier*/);  // uses ofConsole.lockCerr()
                COUT << OFendl << "External libraries used:";
#if !defined(WITH_OPENSSL)
                COUT << " none" << OFendl;
#else
                COUT << OFendl;
#endif
#ifdef WITH_OPENSSL
                COUT << "- " << OPENSSL_VERSION_TEXT << OFendl;
#endif
                return 0;
            }
            if (cmd.findOption("--help"))
            {
                app.printUsage();
            }
        }

        // if (cmd.findOption("--verbose")) opt_verbose=true;

        OFLog::configureFromCommandLine(cmd, app);

        /* command line parameters */
        cmd.getParam(1, opt_dstHost);
        app.checkParam(cmd.getParamAndCheckMinMax(2, opt_dstPort, 1, 65535));
        cmd.getParam(3, opt_dstAE);

        if (cmd.findOption("--timeout"))
        {
            OFCmdUnsignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 1));
            if (opt_timeout > 1)
                opt_exec_timeout = static_cast<unsigned int>(opt_timeout);
        }

        if (cmd.findOption("--aetitle"))
        {
            app.checkValue(cmd.getValue(opt_localAE));
        }

        if (cmd.findOption("--basepath"))
        {
            if (cmd.getValue(opt_basepath) != OFCommandLine::VS_Normal)
            {
                opt_basepath = "";
            }
        }

        // evaluate (most of) the TLS command line options (if we are compiling with OpenSSL)
        tlsOptions.parseArguments(app, cmd);
    }

    if (!opt_basepath.empty())
    {
        setBasePath(opt_basepath.c_str());
    }

    if (opt_exec_timeout > 0)
        dcmConnectionTimeout.set(static_cast<int>(opt_exec_timeout));

    dcmtk::log4cplus::LogLevel ll = somiLogger.getRoot().getLogLevel();

    switch (ll)
    {
        case OFLogger::TRACE_LOG_LEVEL:
        case OFLogger::DEBUG_LOG_LEVEL:
            somi::log::getFactory()->setFilter(DELL_debug);
            break;
        case OFLogger::INFO_LOG_LEVEL:
            somi::log::getFactory()->setFilter(DELL_informational);
            break;
        case OFLogger::WARN_LOG_LEVEL:
            somi::log::getFactory()->setFilter(DELL_warning);
            break;
        case OFLogger::ERROR_LOG_LEVEL:
        case OFLogger::FATAL_LOG_LEVEL:
            somi::log::getFactory()->setFilter(DELL_error);
            break;
        case OFLogger::OFF_LOG_LEVEL:
            somi::log::getFactory()->setFilter(DELL_none);
            break;
    }

    SomiScuCheckEngine engine(
        opt_localAE.c_str(), opt_dstAE.c_str(), opt_dstHost.c_str(), static_cast<unsigned int>(opt_dstPort), opt_exec_timeout);

    engine.Run();

    std::string json;
    engine.getJSON(json);
    printf("%s\n", json.c_str());

    OFStandard::shutdownNetwork();

    somi::log::Free();

    return app_result;
}
