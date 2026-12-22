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
#include <somi/config2.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/dcmdata/dcmxml/xml2dcm.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmjp2k/dj2kutil.h>
#include <dcmtk/dcmjpeg/djutils.h>
#include <dcmtk/dcmjpls/djlsutil.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <openssl/crypto.h>
#include <openssl/opensslv.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <somi/data/pgsql.h>
#include <somi/documents/registry.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/net/address.h>
#include <somi/properties/automationtable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/incomingcalltable.h>
#include <somi/properties/priortable.h>
#include <somi/properties/proxytable.h>
#include <somi/properties/scalars.h>
#include <somi/vendor.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <list>
#include <memory>
#include <semaphore>
#include <string>
#include <utility>

namespace somi
{
namespace conf
{
const unsigned int maxNumberOfDICOMCommitmentQueueWorkers = 10;
const unsigned int maxNumberOfPriorsManagerWorkers = 10;
const unsigned int maxNumberOfPriorRequestManagerWorkers = 5;
const unsigned int maxNumberOfStudyPullerRequestManagerWorkers = 5;
const unsigned int maxNumberOfProxyRequestManagerWorkers = 10;
const unsigned int maxNumberOfStudyCompressorWorkers = 3;
const unsigned int maxNumberOfDataProcessorWorkers = 3;
const unsigned int maxNumberOfStatisticianWorkers = 3;

const unsigned int maxNumberOfDICOMRouterSenders = 100;

const unsigned int maxNumberOfDICOMReceiverWorkers = 500;
const unsigned int maxNumberOfDICOMHandlerWorkers = 100;
const unsigned int maxSizeOfDICOMHandlerQueue = 10000;

const unsigned int maxNumberOfDICOMMonitorWorkers = 20;

const unsigned int maxNumberOfHL7ReceiverWorkers = 100;
const unsigned int maxNumberOfHL7HandlerWorkers = 100;
const unsigned int maxSizeOfHL7HandlerQueue = 1000;

const std::string wampRealm = "somi";
const std::string wampPrefix = "somi.";
const unsigned int maxNumberOfAllowedSessionsPerWampRouter = 500;
}
}

#define ON_THE_FLY_COMPRESSION 1

#ifdef ON_THE_FLY_COMPRESSION
#include <dcmtk/dcmjpeg/djdecode.h> /* for dcmjpeg decoders */
#include <dcmtk/dcmjpeg/djencode.h> /* for dcmjpeg encoders */
#include <dcmtk/dcmjp2k/djdecode.h> /* for dcmj2k decoders */
#include <dcmtk/dcmjp2k/djencode.h> /* for dcmj2k encoders */
#include <dcmtk/dcmdata/dcrledrg.h> /* for DcmRLEDecoderRegistration */
#include <dcmtk/dcmdata/dcrleerg.h> /* for DcmRLEEncoderRegistration */
#include <dcmtk/dcmjpls/djdecode.h> /* for JPEG-LS decoder */
#include <dcmtk/dcmjpls/djencode.h> /* for JPEG-LS encoders */

#if defined(__clang__)
#if __has_warning("-Wmisleading-indentation")
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#endif
#endif
#endif

#include <somi/logfactory.h>
#include <somi/logaccess.h>
#include <somi/logger/library.h>
#include <somi/api/man.h>
#include <somi/dicom/dictionary.h>
#include <somi/process.h>
#include <somi/globals.h>
#include <somi/incoming.h>
#include <somi/automan.h>
#include <somi/client.h>
#include <somi/storages.h>
#include <somi/routes.h>
#include <somi/dcmdb.h>
#include <somi/aes.h>
#include <somi/stats.h>
#include <somi/priors.h>
#include <somi/priorman.h>
#include <somi/pullman.h>
#include <somi/classes.h>
#include <somi/vna.h>
#include <somi/compress.h>
#include <somi/proxies.h>
#include <somi/proxyman.h>
#include <somi/receiver.h>
#include <somi/handler.h>
#include <somi/hl7receiver.h>
#include <somi/hl7handler.h>
#include <somi/hl7.h>
#include <somi/queues.h>
#include <somi/monitor.h>
#include <somi/commitq.h>
#include <somi/dicom/nevtrptlst.h>
#include <somi/messenger.h>
#include <somi/machine/library.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/scripting/library.h>
#include <somi/scripting/disk_registry.h>
#include <somi/scripting/core.h>
#include <somi/scripting/net.h>
#include <somi/scripting/automation.h>
#include <somi/wamp/library.h>
#include <somi/logdcmtk.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/properties/json_storage.h>
#include <somi/authman.h>
#include <somi/certificates.h>
#include <somi/documents/pgsql_storage.h>
#include <somi/data/udt.h>
#include <somi/data/sequence.h>
#include <somi/data/keyvalues.h>
#include <somi/dicom/conformance.h>

#ifdef HAVE_SYSLOG
#include <syslog.h>
#endif

#ifdef HAVE_WINDOWS_H
#include <windows.h> /* this includes either winsock.h or winsock2.h */
#endif

#ifdef WITH_OPENSSL
#include <openssl/rand.h>

void CRYPTO_thread_setup(void);
void CRYPTO_thread_cleanup(void);
#endif
#ifndef _MSC_VER
#include <curl/curl.h>
#endif

// if enabled router keeps all logs levels => debug
static bool g_debug_mode = false;

// storage for redirected cout/cerr
static std::ofstream g_strm_log_cout;
static std::streambuf* g_strm_old_log_cout = nullptr;
static std::ofstream g_strm_log_cerr;
static std::streambuf* g_strm_old_log_cerr = nullptr;

static SomiResourceAccessLogger* g_logAccess = NULL;
static std::binary_semaphore g_mainLoopSemaphore(0);
static SomiDataProcessor* g_processor = NULL;
static somi::dicom::HostMonitor* g_monitor = NULL;
static SomiStorageManager* g_storageManager = NULL;
static SomiRouteManager* g_routeManager = NULL;
static somi::automation::Manager* g_automationManager = NULL;
static SomiStatKeyManager* g_statKeyManager = NULL;
static SomiPriorManager* g_priorManager = NULL;
static SomiPriorRequestManager* g_priorRequestManager = NULL;
static SomiDicomStudyPullerRequestManager* g_dicomStudyPullerRequestManager = NULL;
static SomiAeSOPClassManager* g_sopClassManager = NULL;
static SomiProxyManager* g_proxyManager = NULL;
static SomiProxyRequestManager* g_proxyRequestManager = NULL;
static SomiCommitReportQueue* g_commitReportQueue = NULL;
static SomiDcmNEventReportListManager* g_dicomEventManager = NULL;
static std::shared_ptr<somi::access::AuthorisationManager> g_authManager;
static somi::access::CertificateManager* g_certManager = NULL;
static somi::incoming::CallManager* g_incomingManager = NULL;
static std::unique_ptr<somi::app::client> g_appClient;

// static dePoolTable *g_poolManager = NULL;

static SomiVNA* g_vna = NULL;
static SomiStudyCompressor* g_compressor = NULL;

static somi::dicom::RequestReceiver* g_dicomServiceManager = NULL;
static somi::dicom::RequestHandler* g_dicomHandlerManager = NULL;

static somi::hl7::RequestReceiver* g_hl7ServiceManager = NULL;
static somi::hl7::RequestHandler* g_hl7HandlerManager = NULL;

static somi::dicom::RoutingQueue* g_queueManager = NULL;

static SomiAES* g_aes = NULL;

static SomiHL7* g_hl7 = NULL;

static SomiIPCMessenger* g_ipcMessenger = NULL;

static somi::api::Manager* g_router_api = NULL;

/// set behaviour of the global scripting registry
// TODO: static bool g_enableByteCodeCaching = true;
// TODO: static bool g_enableVMCaching = false;

static STD_NAMESPACE ostream* l_old_cout = NULL;
static STD_NAMESPACE ostream* l_old_cerr = NULL;

static bool changeGlobalLogLevel(enum_somiLogLevel level, bool force = false)
{
    enum_somiLogLevel prevLevel = somi::log::getFactory()->getFilter();

    if (!force && prevLevel == level)
        return true;

    OFLogger::LogLevel of_level;
    switch (level)
    {
        case DELL_none:
            of_level = OFLogger::LogLevel::OFF_LOG_LEVEL;
            break;
        case DELL_error:
            of_level = OFLogger::LogLevel::ERROR_LOG_LEVEL;
            break;
        case DELL_warning:
            of_level = OFLogger::LogLevel::WARN_LOG_LEVEL;
            break;
        case DELL_notice:
            of_level = OFLogger::LogLevel::INFO_LOG_LEVEL;
            break;
        case DELL_informational:
            of_level = OFLogger::LogLevel::INFO_LOG_LEVEL;
            break;
        case DELL_debug:
            of_level = OFLogger::LogLevel::DEBUG_LOG_LEVEL;
            break;
        default:
            of_level = OFLogger::LogLevel::WARN_LOG_LEVEL;
    }

    if (g_debug_mode)
    {
        somiLOG_ERR("in --debug mode we keep the same logging level (debug)");
        if (!somi::log::getFactory()->setFilter(DELL_debug))
            return false;
        OFLog::configure(OFLogger::LogLevel::INFO_LOG_LEVEL);
    }
    else
    {
        if (!somi::log::getFactory()->setFilter(level))
            return false;
        OFLog::configure(of_level);
    }

    if (force)
    {
        somiVLOG_WARN("Set global log level to %s", somiLogLevel_to_str(level));
    }
    else
    {
        somiVLOG_WARN("Changed global log level from %s to %s", somiLogLevel_to_str(prevLevel), somiLogLevel_to_str(level));
    }

    return true;
}

#ifdef _MSC_VER
bool GlobalInit([[maybe_unused]] bool validate_storage, bool debug_mode, int ipc_port)
#else
bool GlobalInit([[maybe_unused]] bool validate_storage, bool debug_mode, int ipc_port, std::string ipc_unix_socket)
#endif
{
    g_debug_mode = debug_mode;

    somi::fsutil::SomiAutoDeleteFile f_starting(getRunTmpPath() + "router.starting");
    if (f_starting.is_ok())
        fprintf(f_starting, "%lld Starting...\n", static_cast<long long>(time(0)));

    somi::fsutil::makeDirectory(getWorkPath());
    somi::fsutil::makeDirectory(getLuaCachePath());

    // initialize XML parser
    DcmXMLParseHelper::initLibrary();

    // to fix problem with SQ in (0507, 0001)
    dcmReadImplPrivAttribMaxLengthAsSQ.set(true);
    dcmIgnoreParsingErrors.set(false);
    // fix problem with unexpected encoding from some modalities
    dcmAcceptUnexpectedImplicitEncoding.set(true);
    // fix incorrect delimitation items
    dcmReplaceWrongDelimitationItem.set(true);
    // fix UN private pixel tags conversion
    dcmEnableUnknownPixelDataVRConversion.set(true);

    // dcmConvertUndefinedLengthOBOWtoSQ.set(true);
    // dcmConvertVOILUTSequenceOWtoSQ.set(true);
    dcmUseExplLengthPixDataForEncTS.set(true);

    g_strm_log_cout.open(
        getLogsPath() + std::filesystem::path::preferred_separator + "cout.log", std::ios::out | std::ios::app);
    if (g_strm_log_cout.is_open())
    {
        g_strm_old_log_cout = std::cout.rdbuf();
        std::cout.rdbuf(g_strm_log_cout.rdbuf());
        ofConsole.setCout(&g_strm_log_cout);
    }

    g_strm_log_cerr.open(
        getLogsPath() + std::filesystem::path::preferred_separator + "cerr.log", std::ios::out | std::ios::app);
    if (g_strm_log_cerr.is_open())
    {
        g_strm_old_log_cerr = std::cerr.rdbuf();
        std::cerr.rdbuf(g_strm_log_cerr.rdbuf());
        ofConsole.setCerr(&g_strm_log_cerr);
    }

    somi::log::Init(getConfPath() + "logfactory.yml",
        getLogsPath(),
        SOMI_DEFAULT_LOGROTATE_MAXSIZE,
        SOMI_DEFAULT_LOGROTATE_COUNT,
        "somid",
        false);
    if (somi::log::getFactory() == nullptr)
        return false;
    dcmtk::log4cplus::configureDcmtkToSOMILogging();
    g_logAccess = new SomiResourceAccessLogger();

    {
        SomiLogStorage* bootLog = somi::log::getFactory()->getLogStorage("boot");
        if (bootLog)
        {
            bootLog->writeVMessage(DELL_informational, DELL_informational, NULL, 0, {}, "PID: %d BOOT ROUTER", getpid());
        }
    }

#ifdef HAVE_SYSLOG
    openlog("somid", LOG_CONS | LOG_PID | LOG_NDELAY, LOG_USER);
#endif
    if (!somi::props::init(getConfPath(), false, std::chrono::milliseconds{ 2000 }))
        return false;

    somi::props::start();

    getPropertiesManager()->persistence().get_logLevel().addEventListener(
        somi::props::ScalarEntity<somi::props::LogLevelScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            enum_somiLogLevel level = DELL_debug;

            switch (scalar.logLevel)
            {
                case somi::props::LogLevelProp::LogLevel::kNone:
                    level = DELL_none;
                    break;
                case somi::props::LogLevelProp::LogLevel::kError:
                    level = DELL_error;
                    break;
                case somi::props::LogLevelProp::LogLevel::kWarning:
                    level = DELL_warning;
                    break;
                case somi::props::LogLevelProp::LogLevel::kNotification:
                    level = DELL_notice;
                    break;
                case somi::props::LogLevelProp::LogLevel::kInformational:
                    level = DELL_informational;
                    break;
                case somi::props::LogLevelProp::LogLevel::kDebug:
                    level = DELL_debug;
                    break;
            }
            changeGlobalLogLevel(level);
        });

    getPropertiesManager()->persistence().get_syslogLevel().addEventListener(
        somi::props::ScalarEntity<somi::props::SyslogLevelScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            enum_somiLogLevel level;

            switch (scalar.syslogLevel)
            {
                case somi::props::SyslogLevelProp::SyslogLevel::kNone:
                    level = DELL_none;
                    break;
                case somi::props::SyslogLevelProp::SyslogLevel::kError:
                    level = DELL_error;
                    break;
                case somi::props::SyslogLevelProp::SyslogLevel::kWarning:
                    level = DELL_warning;
                    break;
                case somi::props::SyslogLevelProp::SyslogLevel::kNotification:
                    level = DELL_notice;
                    break;
                case somi::props::SyslogLevelProp::SyslogLevel::kInformational:
                    level = DELL_informational;
                    break;
                case somi::props::SyslogLevelProp::SyslogLevel::kDebug:
                    level = DELL_debug;
                    break;
            }

            somi::log::getFactory()->setSyslogFilter(level);
            if (level > DELL_none)
            {
                somiVLOG_WARN("syslog verbosity level is %d", level);
            }
        });

    getPropertiesManager()->persistence().get_plainLog().addEventListener(
        somi::props::ScalarEntity<somi::props::PlainLogScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            somi::log::getFactory()->setWritePlainLogs(scalar.plainLog);
        });

    getPropertiesManager()->persistence().get_systemdLog().addEventListener(
        somi::props::ScalarEntity<somi::props::SystemdLogScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            somi::log::getFactory()->setWriteSystemdLogs(scalar.systemdLog);
        });

    getPropertiesManager()->persistence().get_logStorages().addEventListener(
        somi::props::ScalarEntity<somi::props::LogStoragesScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            enum_somiLogLevel level;

            switch (scalar.logStorages)
            {
                case somi::props::LogStoragesProp::LogStorages::kDefault:
                    level = DELL_default;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kNone:
                    level = DELL_none;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kError:
                    level = DELL_error;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kWarning:
                    level = DELL_warning;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kNotification:
                    level = DELL_notice;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kInformational:
                    level = DELL_informational;
                    break;
                case somi::props::LogStoragesProp::LogStorages::kDebug:
                    level = DELL_debug;
                    break;
            }
            auto log = somi::log::getFactory()->getLogStorage(SOMI_STORAGES_LOG, true);
            if (log)
            {
                log->setFilter(level);
                somiVLOG_WARN("new storages verbosity level is %d", level);
            }
        });

    getPropertiesManager()->persistence().get_priorPullerWorkers().addEventListener(
        somi::props::ScalarEntity<somi::props::PriorPullerWorkersScalar>::EventType::kAny,
        "globals_onchange",
        []([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            if (g_dicomStudyPullerRequestManager
                && g_dicomStudyPullerRequestManager->getMaxNumWorkers() != scalar.priorPullerWorkers)
            {
                somiVLOG_INFO("Change number of prior puller workers to %d", static_cast<int>(scalar.priorPullerWorkers));
                g_dicomStudyPullerRequestManager->setMaxNumWorkers(scalar.priorPullerWorkers);
            }
        });

    changeGlobalLogLevel(DELL_warning, true);
    somi::log::getFactory()->setSyslogFilter(DELL_none);
    somi::log::getFactory()->setWritePlainLogs(true);
    somi::log::getFactory()->setWriteSystemdLogs(false);

    somiLOG_INFO("Logging factory started");

    somi::dicom::InitSOMIDefaultConformance();

    somi::data::InitSequences(getDBPath() + "sequence0");

    std::string storagesDatabaseConnection
        = getPropertiesManager()->persistence().get_storagesDatabaseConnection().get().storagesDatabaseConnection;
    if (storagesDatabaseConnection.empty())
        storagesDatabaseConnection = "dbname=" VENDOR_SPECIFIC_DATABASE;

    somi::data::InitUDT(getDBPath() + "tables/",
        std::make_shared<somi::document::PgSQLStorage>(*(GetPgSQLPool()), storagesDatabaseConnection),
        std::make_shared<somi::document::Registry>(),
        60);

    somi::machine::Init(getDBPath());

    std::string keyValuesConnection = getPropertiesManager()->persistence().get_keyValuesConnection().get().keyValuesConnection;
    OFCondition cond = somi::data::InitKeyValues(!keyValuesConnection.empty(), keyValuesConnection);
    if (cond.good())
    {
        somiVLOG_NOTICE("SOMI Key/Value database is initialized... [%u]", deGetHeapSize(true));
    }
    else
    {
        somiVLOG_WARN("SOMI Failed to initialize Key/Value database [%s], [%u]", cond.text(), deGetHeapSize(true));
    }

    somiVLOG_NOTICE("NS-SOMI starting... [%u]", deGetHeapSize(true));

    auto _ActiveScriptingModules = somi::lua::CoreScriptingModules(
        std::make_shared<somi::lua::DiskRegistry>(
            std::list<std::string>{ getDBPath() + "/scripts/users", getDBPath() + "/scripts/somi" }),
        getDBPath() + "scripts" + std::filesystem::path::preferred_separator + "sandbox");
    _ActiveScriptingModules.splice(_ActiveScriptingModules.end(), somi::lua::NetworkScriptingModules());
    _ActiveScriptingModules.splice(_ActiveScriptingModules.end(), somi::lua::AutomationScriptingModules());

    somi::lua::Init(SomiLogger(somi::log::getFactory(), "somid"), std::move(_ActiveScriptingModules));

    somiVLOG_NOTICE("Lua VM Factory is started [%u]", deGetHeapSize(true));

#ifdef ON_THE_FLY_COMPRESSION
    // register global JPEG decompression codecs
    DJDecoderRegistration::registerCodecs(EDC_photometricInterpretation, EUC_never);

    // register global JPEG compression codecs
    DJEncoderRegistration::registerCodecs(ECC_lossyYCbCr, EUC_never);

    // register global JPEG-LS decompression codecs
    DJLSDecoderRegistration::registerCodecs(EJLSUC_never);

    // register global JPEG-LS compression codecs
    DJLSEncoderRegistration::registerCodecs(0, 0, 0, 0, true, 0, true, EJLSUC_never);

    // register global JPEG-2000 decompression codecs
    DJ2KDecoderRegistration::registerCodecs(EJ2KUC_never);

    // register global JPEG-2000 compression codecs
    DJ2KEncoderRegistration::registerCodecs(0, true, EJ2KUC_never, false, EJ2PC_auto);

    // register RLE compression codec
    DcmRLEEncoderRegistration::registerCodecs();

    // register RLE decompression codec
    DcmRLEDecoderRegistration::registerCodecs();

#endif

    SomiLoadDictionaries();

#ifdef WITH_OPENSSL
    // now init SSL libraries
    DcmTLSTransportLayer::initializeOpenSSL();
    CRYPTO_thread_setup();

    time_t ttm;
    ttm = time(0);
    RAND_seed(&ttm, sizeof(ttm));
#endif

#ifndef _MSC_VER
    curl_global_init(CURL_GLOBAL_ALL);
#endif

    somi::data::getSequences()->init(false, "proxy-move-id", 10000, 10000, 65535, 1);

    g_dicomEventManager = new SomiDcmNEventReportListManager();
    g_dicomEventManager->open();

    g_processor = new SomiDataProcessor(somi::conf::maxNumberOfDataProcessorWorkers);

    g_ipcMessenger = new SomiIPCMessenger();
    if (g_ipcMessenger)
    {
#ifdef _MSC_VER
        if (ipc_port > 0)
        {
            g_ipcMessenger->setTcpPort(ipc_port);
        }
        else
        {
            g_ipcMessenger->setTcpPort(34443);
        }
#else
        if (!ipc_unix_socket.empty())
        {
            g_ipcMessenger->setUnixPath(ipc_unix_socket);
        }
        else if (ipc_port > 0)
        {
            g_ipcMessenger->setTcpPort(ipc_port);
        }
        else
        {
            g_ipcMessenger->setUnixPath("/var/run/" VENDOR_SPECIFIC_PATH "/ipcman");
        }
#endif
    }

    g_commitReportQueue = new SomiCommitReportQueue(somi::conf::maxNumberOfDICOMCommitmentQueueWorkers);

    g_incomingManager = new somi::incoming::CallManager(getPropertiesManager()->persistence().get_incomingCallTable());
    g_incomingManager->open();
    somiVLOG_NOTICE("Incoming call status manager is started [%u]", deGetHeapSize(true));

    g_automationManager = new somi::automation::Manager(getPropertiesManager()->persistence().get_automationTable());
    g_automationManager->open();
    somiVLOG_NOTICE("DICOM stream filters manager is started [%u]", deGetHeapSize(true));

    g_statKeyManager = new SomiStatKeyManager(somi::conf::maxNumberOfStatisticianWorkers);
    g_statKeyManager->open();
    somiVLOG_NOTICE("Statistics manager is created [%u]", deGetHeapSize(true));

    g_priorManager = new SomiPriorManager(
        somi::conf::maxNumberOfPriorsManagerWorkers, getPropertiesManager()->persistence().get_priorTable());
    somiVLOG_NOTICE("Prior manager is created [%u]", deGetHeapSize(true));

    g_proxyManager = new SomiProxyManager(getPropertiesManager()->persistence().get_proxyTable());
    g_proxyManager->open();
    somiVLOG_NOTICE("Proxy manager is created [%u]", deGetHeapSize(true));

    g_sopClassManager = new SomiAeSOPClassManager();
    g_sopClassManager->open();
    somiVLOG_NOTICE("SOP Class manager is created [%u]", deGetHeapSize(true));

    g_priorRequestManager = new SomiPriorRequestManager(somi::conf::maxNumberOfPriorRequestManagerWorkers);

    g_dicomStudyPullerRequestManager
        = new SomiDicomStudyPullerRequestManager(somi::conf::maxNumberOfStudyPullerRequestManagerWorkers);

    g_proxyRequestManager = new SomiProxyRequestManager(somi::conf::maxNumberOfProxyRequestManagerWorkers);

    g_vna = new SomiVNA();
    g_vna->open();
    somiLOG_NOTICE("VNA started");

    g_dicomHandlerManager
        = new somi::dicom::RequestHandler(somi::conf::maxNumberOfDICOMHandlerWorkers, somi::conf::maxSizeOfDICOMHandlerQueue);
    g_dicomHandlerManager->start();
    somiVLOG_NOTICE("Dicom request handler manager is started [%u]", deGetHeapSize(true));

    g_dicomServiceManager = new somi::dicom::RequestReceiver(somi::conf::maxNumberOfDICOMReceiverWorkers);
    g_dicomServiceManager->start();
    somiVLOG_NOTICE("Dicom service manager is started [%u]", deGetHeapSize(true));

    g_hl7HandlerManager
        = new somi::hl7::RequestHandler(somi::conf::maxNumberOfHL7HandlerWorkers, somi::conf::maxSizeOfHL7HandlerQueue);
    g_hl7HandlerManager->start();
    somiVLOG_NOTICE("HL7 request handler manager is started [%u]", deGetHeapSize(true));

    g_hl7ServiceManager = new somi::hl7::RequestReceiver(somi::conf::maxNumberOfHL7ReceiverWorkers);
    g_hl7ServiceManager->start();
    somiVLOG_NOTICE("HL7 service manager is started [%u]", deGetHeapSize(true));

    // pre allocate queues...
    g_queueManager = new somi::dicom::RoutingQueue(somi::conf::maxNumberOfDICOMRouterSenders);

    g_aes = new SomiAES();
    g_aes->open();
    somiVLOG_NOTICE("AES started [%u]", deGetHeapSize(true));

    g_hl7 = new SomiHL7();
    g_hl7->open();
    somiVLOG_NOTICE("HL7 started [%u]", deGetHeapSize(true));

    g_routeManager = new SomiRouteManager();
    g_routeManager->open();
    somiVLOG_NOTICE("Route manager is started [%u]", deGetHeapSize(true));

    g_compressor = new SomiStudyCompressor(somi::conf::maxNumberOfStudyCompressorWorkers);
    g_compressor->start();
    somiVLOG_NOTICE("Compress manager started [%u]", deGetHeapSize(true));

    g_storageManager = new SomiStorageManager(getPropertiesManager()->persistence().get_storageTable());
    g_storageManager->open();
    somiVLOG_NOTICE("Storage manager is started [%u]", deGetHeapSize(true));

    g_monitor = new somi::dicom::HostMonitor(somi::conf::maxNumberOfDICOMMonitorWorkers);
    g_monitor->start();
    somiVLOG_NOTICE("Host monitor is started [%u]", deGetHeapSize(true));

    g_queueManager->start();
    somiVLOG_NOTICE("Queue manager is started [%u]", deGetHeapSize(true));

    g_priorRequestManager->start();
    somiVLOG_NOTICE("Prior request manager is started [%u]", deGetHeapSize(true));

    //    g_priorRequestManager->start("proxy man");
    somiVLOG_NOTICE("Proxy request manager is started [%u]", deGetHeapSize(true));

    g_dicomStudyPullerRequestManager->start();
    somiVLOG_NOTICE("Dicom study puller request manager is started [%u]", deGetHeapSize(true));

    g_processor->start();
    somiVLOG_NOTICE("Incoming data processor is started [%u]", deGetHeapSize(true));

    g_ipcMessenger->start();
    somiVLOG_NOTICE("IPC Messenger started [%u]", deGetHeapSize(true));

    g_commitReportQueue->start();
    somiVLOG_NOTICE("Commitment N-Report queue manager is started [%u]", deGetHeapSize(true));

    g_statKeyManager->start();
    somiVLOG_NOTICE("Statistics manager is started [%u]", deGetHeapSize(true));

    g_priorManager->start();
    somiVLOG_NOTICE("Scheduled priors puller manager is started [%u]", deGetHeapSize(true));

    g_proxyRequestManager->start();
    somiVLOG_NOTICE("Proxy request manager is started [%u]", deGetHeapSize(true));

    somiVLOG_DEBUG("List of acceptable fields for Worklist SCP:\n%s", SomiDcmDb::getAllowedMWLFields().c_str());

    g_authManager
        = std::make_shared<somi::access::AuthorisationManager>(getPropertiesManager()->persistence().get_oauthAccessTable());
    g_authManager->start();
    somiVLOG_NOTICE("Authorisation manager is started [%u]", deGetHeapSize(true));

    g_certManager = new somi::access::CertificateManager(getPropertiesManager()->persistence().get_certificateTable());
    g_certManager->open();
    somiVLOG_NOTICE("Certificate manager is started [%u]", deGetHeapSize(true));

    g_router_api = new somi::api::Manager(getPropertiesManager()->persistence(), somi::lua::getFactory());
    g_router_api->open(getRunSockFilePath(somi::config::webapi_uds_file), 8088, getLogsPath());
    if (g_router_api->start())
    {
        somiVLOG_NOTICE("Web API service started [%u]", deGetHeapSize(true));
    }
    else
    {
        somiLOG_WARN("Failed to start Web API service");
    }
    getPropertiesStorage()->read();

    somi::wamp::init(SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG),
        g_authManager,
        somi::net::UnixDomainAddress(getRunSockFilePath(somi::config::wamp_raw_uds_file)),
        somi::net::UnixDomainAddress(getRunSockFilePath(somi::config::wamp_ws_uds_file)),
        somi::conf::maxNumberOfAllowedSessionsPerWampRouter,
        somi::conf::wampRealm,
        somi::conf::wampPrefix);
    somi::wamp::start();
    somiVLOG_NOTICE("local WAMP router is started [%u]", deGetHeapSize(true));

    g_appClient = std::make_unique<somi::app::client>(SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG));
    g_appClient->start();
    somiVLOG_NOTICE("Application Client is started [%u]", deGetHeapSize(true));

    return true;
}

bool GlobalFree()
{
    somiVLOG_NOTICE("NS-SOMI stopping...[%u]", deGetHeapSize(true));

    g_appClient->stop();

    somi::wamp::stop();
    somi::wamp::free();
    somi::props::stop();

    if (g_router_api)
    {
        g_router_api->stop();
    }

    if (g_authManager)
    {
    }

    // cancellation is atomic opcode
    {
        g_dicomServiceManager->cancel();
        g_dicomHandlerManager->cancel();
        g_hl7ServiceManager->cancel();
        g_hl7HandlerManager->cancel();
        g_queueManager->cancel();
        g_monitor->cancel();
        g_priorManager->cancel();
        g_statKeyManager->cancel();
        g_proxyRequestManager->cancel();
        g_dicomStudyPullerRequestManager->cancel();
        g_priorRequestManager->cancel();
        g_compressor->cancel();
        g_processor->cancel();
        g_commitReportQueue->cancel();
        g_ipcMessenger->cancel();
        g_authManager->cancel();
    }

    if (g_dicomServiceManager)
    {
        somiVLOG_NOTICE("Stopping Dicom service manager...[%u]", deGetHeapSize(true));
        g_dicomServiceManager->join();
    }

    if (g_dicomHandlerManager)
    {
        somiVLOG_NOTICE("Stopping Dicom request handler manager...[%u]", deGetHeapSize(true));
        g_dicomHandlerManager->join();
    }

    if (g_hl7ServiceManager)
    {
        somiVLOG_NOTICE("Stopping HL7 service manager...[%u]", deGetHeapSize(true));
        g_hl7ServiceManager->join();
    }

    if (g_hl7HandlerManager)
    {
        somiVLOG_NOTICE("Stopping HL7 request handler manager...[%u]", deGetHeapSize(true));
        g_hl7HandlerManager->join();
    }
    if (g_queueManager)
    {
        somiVLOG_NOTICE("Stopping queue manager...[%u]", deGetHeapSize(true));
        g_queueManager->join();
    }
    if (g_monitor)
    {
        somiVLOG_NOTICE("Stopping host monitor...[%u]", deGetHeapSize(true));
        g_monitor->join();
    }
    if (g_priorManager)
    {
        somiVLOG_NOTICE("Stopping Scheduled priors puller manager...[%u]", deGetHeapSize(true));
        g_priorManager->join();
    }
    if (g_statKeyManager)
    {
        somiVLOG_NOTICE("Stopping statistics manager...[%u]", deGetHeapSize(true));
        g_statKeyManager->join();
    }
    if (g_dicomStudyPullerRequestManager)
    {
        somiVLOG_NOTICE("Stopping dicom study puller request manager...[%u]", deGetHeapSize(true));
        g_dicomStudyPullerRequestManager->join();
    }
    if (g_priorRequestManager)
    {
        somiVLOG_NOTICE("Stopping prior request manager...[%u]", deGetHeapSize(true));
        g_priorRequestManager->join();
    }
    if (g_proxyRequestManager)
    {
        somiVLOG_NOTICE("Stopping proxy request manager...[%u]", deGetHeapSize(true));
        g_proxyRequestManager->join();
    }

    if (g_processor)
    {
        somiVLOG_NOTICE("Stopping data processor...[%u]", deGetHeapSize(true));
        g_processor->join();
    }

    if (g_commitReportQueue)
    {
        somiVLOG_NOTICE("Stopping Commitment N-Report queue manager...[%u]", deGetHeapSize(true));
        g_commitReportQueue->join();
    }

    if (g_ipcMessenger)
    {
        somiVLOG_NOTICE("Stopping IPC Messenger...[%u]", deGetHeapSize(true));
        g_ipcMessenger->join();
    }
    //
    if (g_dicomHandlerManager)
    {
        delete g_dicomHandlerManager;
        g_dicomHandlerManager = NULL;
    }

    if (g_dicomServiceManager)
    {
        // okay now it is safe to free tcp manager
        delete g_dicomServiceManager;
        g_dicomServiceManager = NULL;
    }

    if (g_hl7ServiceManager)
    {
        delete g_hl7ServiceManager;
        g_hl7ServiceManager = NULL;
    }

    if (g_hl7HandlerManager)
    {
        delete g_hl7HandlerManager;
        g_hl7HandlerManager = NULL;
    }
    if (g_queueManager)
    {
        delete g_queueManager;
        g_queueManager = NULL;
    }
    if (g_monitor)
    {
        delete g_monitor;
        g_monitor = NULL;
    }
    if (g_dicomStudyPullerRequestManager)
    {
        delete g_dicomStudyPullerRequestManager;
        g_dicomStudyPullerRequestManager = NULL;
    }
    if (g_priorRequestManager)
    {
        delete g_priorRequestManager;
        g_priorRequestManager = NULL;
    }
    if (g_proxyRequestManager)
    {
        delete g_proxyRequestManager;
        g_proxyRequestManager = NULL;
    }
    if (g_vna)
    {
        somiLOG_NOTICE("Stopping DICOM VNA...");
        delete g_vna;
        g_vna = NULL;
    }
    if (g_processor)
    {
        delete g_processor;
        g_processor = NULL;
    }
    if (g_commitReportQueue)
    {
        delete g_commitReportQueue;
        g_commitReportQueue = NULL;
    }
    if (g_ipcMessenger)
    {
        delete g_ipcMessenger;
        g_ipcMessenger = NULL;
    }
    if (g_routeManager)
    {
        somiVLOG_NOTICE("Stopping route manager...[%u]", deGetHeapSize(true));
        delete g_routeManager;
        g_routeManager = NULL;
    }
    if (g_aes)
    {
        somiVLOG_NOTICE("Stopping AES...[%u]", deGetHeapSize(true));
        delete g_aes;
        g_aes = NULL;
    }
    if (g_hl7)
    {
        somiVLOG_NOTICE("Stopping HL7...[%u]", deGetHeapSize(true));
        delete g_hl7;
        g_hl7 = NULL;
    }
    if (g_automationManager)
    {
        somiVLOG_NOTICE("Stopping DICOM stream filters...[%u]", deGetHeapSize(true));
        delete g_automationManager;
        g_automationManager = NULL;
    }
    if (g_statKeyManager)
    {
        somiVLOG_NOTICE("Stopping statistics manager...[%u]", deGetHeapSize(true));
        delete g_statKeyManager;
        g_statKeyManager = NULL;
    }
    if (g_proxyManager)
    {
        somiVLOG_NOTICE("Stopping proxy manager...[%u]", deGetHeapSize(true));
        delete g_proxyManager;
        g_proxyManager = NULL;
    }
    if (g_priorManager)
    {
        somiVLOG_NOTICE("Stopping prior manager...[%u]", deGetHeapSize(true));
        delete g_priorManager;
        g_priorManager = NULL;
    }
    if (g_sopClassManager)
    {
        somiVLOG_NOTICE("Stopping SOP Class manager...[%u]", deGetHeapSize(true));
        delete g_sopClassManager;
        g_sopClassManager = NULL;
    }
    if (g_compressor)
    {
        somiVLOG_NOTICE("Stopping compress manager...[%u]", deGetHeapSize(true));
        g_compressor->join();
        delete g_compressor;
        g_compressor = NULL;
    }
    if (g_storageManager)
    {
        somiVLOG_NOTICE("Stopping storage manager...[%u]", deGetHeapSize(true));
        delete g_storageManager;
        g_storageManager = NULL;
    }

    if (g_dicomEventManager)
    {
        delete g_dicomEventManager;
        g_dicomEventManager = NULL;
    }

    {
        somiVLOG_NOTICE("Releasing Lua VM Factory...[%u]", deGetHeapSize(true));
        somi::lua::Free();
    }

    if (g_router_api)
    {
        somiVLOG_NOTICE("Releasing web api manager...[%u]", deGetHeapSize(true));
        g_router_api->close();
        delete g_router_api;
        g_router_api = NULL;
    }

    if (g_incomingManager)
    {
        somiVLOG_NOTICE("Releasing Incoming call status manager...[%u]", deGetHeapSize(true));
        delete g_incomingManager;
        g_incomingManager = NULL;
    }

    if (g_certManager)
    {
        somiVLOG_NOTICE("Releasing Certificate manager...[%u]", deGetHeapSize(true));
        delete g_certManager;
        g_certManager = NULL;
    }

    if (g_authManager)
    {
        somiVLOG_NOTICE("Releasing Authorisation manager...[%u]", deGetHeapSize(true));
        g_authManager->join();
        g_authManager.reset();
    }

    if (g_appClient)
    {
        somiVLOG_NOTICE("Releasing Application Client...[%u]", deGetHeapSize(true));
        g_appClient->join();
        g_appClient.reset();
    }

    somi::props::free();

    //
    // force to flush the sequence(s) state
    somi::data::getSequences()->flush();

    somi::data::FreeSequences();
    somi::data::FreeUDT();
    somi::data::FreeKeyValues();
    somi::machine::Free();

    somiVLOG_NOTICE("NS-SOMI stopped...[%u]", deGetHeapSize(true));

    if (somi::log::getFactory() != nullptr)
    {
        somiVLOG_NOTICE("Releasing logging factory...[%u]", deGetHeapSize(true));
        if (g_logAccess)
        {
            delete g_logAccess;
            g_logAccess = NULL;
        }
        SomiLogStorage* bootLog = somi::log::getFactory()->getLogStorage("boot");
        if (bootLog)
        {
            bootLog->writeVMessage(DELL_informational, DELL_informational, NULL, 0, {}, "PID: %d SHUTDOWN ROUTER", getpid());
        }
        somi::log::Free();

        if (l_old_cout)
            ofConsole.setCout(l_old_cout);
        if (l_old_cerr)
            ofConsole.setCerr(l_old_cerr);
    }

#ifdef ON_THE_FLY_COMPRESSION
    // deregister JPEG codecs
    DJDecoderRegistration::cleanup();
    DJEncoderRegistration::cleanup();

    // deregister JPEG-LS codecs
    DJLSDecoderRegistration::cleanup();
    DJLSEncoderRegistration::cleanup();

    // deregister JPEG-2000 codecs
    DJ2KDecoderRegistration::cleanup();
    DJ2KEncoderRegistration::cleanup();

    // deregister RLE codecs
    DcmRLEDecoderRegistration::cleanup();
    DcmRLEEncoderRegistration::cleanup();
#endif

    DcmXMLParseHelper::cleanupLibrary();

#ifdef WITH_OPENSSL
#if OPENSSL_VERSION_NUMBER < 0x10100000L
    ENGINE_cleanup();
    CONF_modules_unload(1);
    // Releases the resources allocated by SSL_load_error_strings() function call
    EVP_cleanup();

    CRYPTO_cleanup_all_ex_data();
    ERR_free_strings();
#ifdef ERR_remove_thread_state
    ERR_remove_thread_state(NULL);
#else
    ERR_remove_state(0);
#endif
#else
    CRYPTO_thread_cleanup();
    OPENSSL_cleanup();
#endif
#endif

#ifdef HAVE_SYSLOG
    closelog();
#endif
#ifndef _MSC_VER
    curl_global_cleanup();
#endif

    // восстанавливаем состояние стандартных потоков вывода
    if (g_strm_log_cout.is_open())
    {
        if (g_strm_old_log_cout)
            std::cout.rdbuf(g_strm_old_log_cout);
        g_strm_log_cout.close();
    }
    if (g_strm_log_cerr.is_open())
    {
        if (g_strm_old_log_cerr)
            std::cerr.rdbuf(g_strm_old_log_cerr);
        g_strm_log_cerr.close();
    }

    return true;
}

SomiLogStorageFactory* getLogStorageFactory()
{
    return somi::log::getFactory();
}

SomiResourceAccessLogger* getAccessLogger()
{
    return g_logAccess;
}

std::binary_semaphore& getMainLoopSemaphore()
{
    return g_mainLoopSemaphore;
}

SomiDataProcessor* getDataProcessor()
{
    return g_processor;
}

somi::dicom::HostMonitor* getHostMonitor()
{
    return g_monitor;
}

SomiAES* getAES()
{
    return g_aes;
}

SomiHL7* getHL7()
{
    return g_hl7;
}

SomiStorageManager* getStorageManager()
{
    return g_storageManager;
}

SomiRouteManager* getRouteManager()
{
    return g_routeManager;
}

somi::dicom::RequestReceiver* getDicomServiceManager()
{
    return g_dicomServiceManager;
}

somi::dicom::RequestHandler* getDicomRequestHandlerManager()
{
    return g_dicomHandlerManager;
}

somi::hl7::RequestReceiver* getHL7TCPServiceManager()
{
    return g_hl7ServiceManager;
}

somi::hl7::RequestHandler* getHL7RequestHandlerManager()
{
    return g_hl7HandlerManager;
}

somi::dicom::RoutingQueue* getQueueManager()
{
    return g_queueManager;
}

somi::automation::Manager* getAutomationManager()
{
    return g_automationManager;
}

somi::access::AuthorisationManager* getAuthorisationManager()
{
    return g_authManager.get();
}

somi::access::CertificateManager* getCertificateManager()
{
    return g_certManager;
}

SomiStatKeyManager* getStatKeyManager()
{
    return g_statKeyManager;
}

SomiPriorManager* getPriorManager()
{
    return g_priorManager;
}

SomiProxyManager* getProxyManager()
{
    return g_proxyManager;
}

SomiProxyRequestManager* getProxyRequestManager()
{
    return g_proxyRequestManager;
}

SomiPriorRequestManager* getPriorRequestManager()
{
    return g_priorRequestManager;
}

SomiDicomStudyPullerRequestManager* getDicomStudyPullerRequestManager()
{
    return g_dicomStudyPullerRequestManager;
}

SomiVNA* getVNA()
{
    return g_vna;
}

SomiStudyCompressor* getCompressor()
{
    return g_compressor;
}

SomiAeSOPClassManager* getSOPClassManager()
{
    return g_sopClassManager;
}

SomiIPCMessenger* getIPCMessenger()
{
    return g_ipcMessenger;
}

SomiCommitReportQueue* getCommitReportQueue()
{
    return g_commitReportQueue;
}

SomiDcmNEventReportListManager* getDicomEventManager()
{
    return g_dicomEventManager;
}

somi::incoming::CallManager* getIncomingCallManager()
{
    return g_incomingManager;
}

unsigned int getTimeoutUpperLimit()
{
    return getPropertiesManager()->persistence().get_tcpTimeoutUpperLimit().get().tcpTimeoutUpperLimit;
}
