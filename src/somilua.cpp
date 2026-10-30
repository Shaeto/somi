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
#include <stdlib.h>
#include <somi/config.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmjpeg/djutils.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/ofstd/oftypes.h>
#include <openssl/opensslv.h>
#include <time.h>
#include <somi/data/container.h>
#include <somi/net/session.h>
#include <somi/scripting/factory.h>
#include <somi/scripting/interpreter.h>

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
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/dcmdata/cmdlnarg.h>
#include <somi/logfactory.h>
#include <somi/logger/library.h>
#include <somi/dataobj.h>
#include <somi/hl7/message.h>
#include <somi/scripting/library.h>
#include <somi/scripting/disk_registry.h>
#include <somi/scripting/core.h>
#include <somi/scripting/context.h>
#include <somi/data/pgsql.h>
#include <somi/data/udt.h>
#include <somi/data/sequence.h>
#include <somi/dicom/conformance.h>
#include <somi/documents/pgsql_storage.h>
#include <somi/documents/cached_registry.h>
#include <somi/global_path.h>
#include <somi/utils/fsutils.h>
#include <somi/properties/man.h>
#include <somi/properties/json_storage.h>
#include <openssl/rand.h>
#include <filesystem>
#include <list>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

#include "libxml/parser.h"

void CRYPTO_thread_setup(void);
void CRYPTO_thread_cleanup(void);

#ifndef APP_VERSION
#define APP_VERSION "2.0.0"
#endif

#define SOMI_CONSOLE_APPLICATION "somilua"
#define SOMI_CONSOLE_DESCRIPTION "NS-SOMI Scripting Language"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " NSSOMI_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);
;

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;
static bool opt_single_log_file = false;
static Uint32 opt_exec_timeout = 0;
static std::string opt_input_dicom;
static std::string opt_output_dicom;
static std::string opt_input_hl7;
static std::string opt_output_hl7;
static std::string opt_script_file;

static std::string opt_srcAE;
static std::string opt_srcHost;
static std::string opt_localAE;
static std::string opt_localAddr;
static OFCmdSignedInt opt_localPort = -1;
static OFCmdString opt_basepath;
static std::list<std::string> opt_luaArgs;

OFLogger somiGetLogger()
{
    return somiLogger;
}

static std::string g_strLogsPath;
static std::string g_strWorkPath;
static std::string g_strBasePath;
static std::string g_strDbPath;
static std::string g_strCertsPath;
static std::string g_strConfigPath;

SomiLogStorageFactory* getLogStorageFactory()
{
    return somi::log::getFactory();
}

static somi::props::Manager* g_propertiesManager = NULL;
static somi::props::JsonStorage* g_propertiesStorage = NULL;

somi::props::Manager* getPropertiesManager()
{
    return g_propertiesManager;
}

unsigned int getTimeoutUpperLimit()
{
    return 21966;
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
#endif

static void registerCodecs()
{
#ifdef ON_THE_FLY_COMPRESSION
    E_DecompressionColorSpaceConversion opt_decompCSconversion = EDC_photometricInterpretation;

    // register global JPEG decompression codecs
    DJDecoderRegistration::registerCodecs(opt_decompCSconversion);

    // register global JPEG compression codecs
    DJEncoderRegistration::registerCodecs();

    // register global JPEG-LS decompression codecs
    DJLSDecoderRegistration::registerCodecs();

    // register global JPEG-LS compression codecs
    DJLSEncoderRegistration::registerCodecs();

    // register global JPEG-2000 decompression codecs
    DJ2KDecoderRegistration::registerCodecs();

    // register global JPEG-2000 compression codecs
    DJ2KEncoderRegistration::registerCodecs();

    // register RLE compression codec
    DcmRLEEncoderRegistration::registerCodecs();

    // register RLE decompression codec
    DcmRLEDecoderRegistration::registerCodecs();
#endif
}

static void cleanupCodecs()
{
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
}

int main(int argc, char* argv[])
{
    int app_result = 0;


#ifdef HAVE_GUSI_H
    /* needed for Macintosh */
    GUSISetup(GUSIwithSIOUXSockets);
    GUSISetup(GUSIwithInternetSockets);
#endif

#ifdef HAVE_WINSOCK_H
    WSAData winSockData;
    /* we need at least version 1.1 */
    WORD winSockVersionNeeded = MAKEWORD(1, 1);
    auto err = WSAStartup(winSockVersionNeeded, &winSockData);
    if (err != 0)
    {
        /* Tell the user that we could not find a usable */
        /* Winsock DLL.                                  */
        printf("WSAStartup failed with error: %d\n", err);
        exit(1);
    }
#endif

    DcmTLSTransportLayer::initializeOpenSSL();
    CRYPTO_thread_setup();

    time_t ttm;
    ttm = time(0);
    RAND_seed(&ttm, sizeof(ttm));

    srand((unsigned int) time(0));

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);

    cmd.addParam("lua-in", "some additioanl param will be passed to lua", OFCmdParam::PM_MultiOptional);

    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--single-log-file", "write all log messages to the single file (/var/log/novoscript/somilua.log)");

        OFLog::addOptions(cmd);
    }

    cmd.addGroup("script parameters:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption(
            "--timeout", "+t", 1, "[s]econds integer (default: 5)", "set script lifetime (to prevent infinite loops)");
        cmd.addOption("--script", "-s", 1, "[s]cript file name", "set script file name");
        cmd.addOption("--input-dicom", "-di", 1, "[i]nput dicom file name", "set inpit dicom object file name");
        cmd.addOption("--output-dicom", "-do", 1, "[o]utput dicom file name", "set output dicom object file name");
        cmd.addOption("--input-hl7", "-hi", 1, "[i]nput hl7 file name", "set inpit hl7 object file name");
        cmd.addOption("--output-hl7", "-ho", 1, "[o]utput hl7 file name", "set output hl7 object file name");
        cmd.addOption("--src-ae", "-sae", 1, "source device AE Title", "set source device AE Title");
        cmd.addOption("--src-host", "-shn", 1, "source device Host name", "set source device Host name");
        cmd.addOption("--local-ae", "-lae", 1, "local device AE Title", "set local device AE Title");
        cmd.addOption("--local-addr", "-lad", 1, "local device IP address", "set local device IP address");
        cmd.addOption("--local-port", "-lap", 1, "local device IP port", "set local device IP port");
        cmd.addOption(
            "--basepath", 1, "base path for config files, database, etc", "set base path for config files, database, etc");
    }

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

                return 0;
            }
            if (cmd.findOption("--help"))
            {
                app.printUsage();
            }
        }

        if (cmd.findOption("--verbose"))
            opt_verbose = true;

        if (cmd.findOption("--debug"))
            opt_debug = true;

        if (cmd.findOption("--single-log-file"))
            opt_single_log_file = true;

        OFLog::configureFromCommandLine(cmd, app);

        if (cmd.findOption("--timeout"))
        {
            OFCmdUnsignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 0));
            opt_exec_timeout = OFstatic_cast(int, opt_timeout);
        }

        if (cmd.findOption("--script"))
        {
            app.checkValue(cmd.getValue(opt_script_file));
        }

        if (cmd.findOption("--input-dicom"))
        {
            app.checkValue(cmd.getValue(opt_input_dicom));
        }

        if (cmd.findOption("--output-dicom"))
        {
            app.checkValue(cmd.getValue(opt_output_dicom));
        }

        if (cmd.findOption("--input-hl7"))
        {
            app.checkValue(cmd.getValue(opt_input_hl7));
        }

        if (cmd.findOption("--output-hl7"))
        {
            app.checkValue(cmd.getValue(opt_output_hl7));
        }

        if (cmd.findOption("--src-ae"))
        {
            app.checkValue(cmd.getValue(opt_srcAE));
        }

        if (cmd.findOption("--src-host"))
        {
            app.checkValue(cmd.getValue(opt_srcHost));
        }

        if (cmd.findOption("--local-ae"))
        {
            app.checkValue(cmd.getValue(opt_localAE));
        }

        if (cmd.findOption("--local-addr"))
        {
            app.checkValue(cmd.getValue(opt_localAddr));
        }

        if (cmd.findOption("--local-port"))
        {
            app.checkValue(cmd.getValueAndCheckMinMax(opt_localPort, 0, 65535));
        }

        if (cmd.findOption("--basepath"))
        {
            if (cmd.getValue(opt_basepath) != OFCommandLine::VS_Normal)
            {
                opt_basepath = "";
            }
        }

        /* create list of input files */
        std::string paramValue;

        const int paramCount = cmd.getParamCount();
        /* iterate over all input filenames */
        for (int i = 1; i <= paramCount; i++)
        {
            cmd.getParam(i, paramValue);
            opt_luaArgs.push_back(paramValue);
        }
    }

    if (opt_script_file.empty())
    {
        app.printUsage();
        exit(1);
    }

    if (!opt_basepath.empty())
    {
        setBasePath(opt_basepath.c_str());
    }

    somi::fsutil::makeDirectory(getLuaCachePath());

    enum_somiLogLevel logLevel = DELL_warning;

#ifdef _MSC_VER  // disable migration for lua log files
    SetEnvironmentVariableA("DISABLE_LOG_MIGRATION", "1");
#else
    setenv("DISABLE_LOG_MIGRATION", "1", 1);
#endif

    somi::log::Init("", getLogsPath(), SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF, "somilua", false);
    if (opt_debug)
    {
        logLevel = DELL_debug;
    }
    else if (opt_verbose)
    {
        logLevel = DELL_informational;
    }
    somi::log::getFactory()->setFilter(logLevel);

    if (opt_single_log_file)
        somi::log::getFactory()->redirectModule("somilua");

    somi::dicom::InitSOMIDefaultConformance();

    g_propertiesManager = new somi::props::Manager();
    g_propertiesManager->start();

    g_propertiesStorage = new somi::props::JsonStorage(g_propertiesManager->persistence(), getConfPath());
    g_propertiesStorage->open(true);

    g_propertiesStorage->read();

    auto _ActiveScriptingModules = somi::lua::CoreScriptingModules(
        std::make_shared<somi::lua::DiskRegistry>(
            std::list<std::string>{ getDBPath() + "/scripts/users", getDBPath() + "/scripts/somi" }),
        getDBPath() + "scripts" + std::filesystem::path::preferred_separator + "sandbox");

    // todo:
    // _ActiveScriptingModules.splice(_ActiveScriptingModules.end(), somi::lua::NetworkScriptingModules());

    //    _ActiveScriptingModules.splice(_ActiveScriptingModules.end(), somi::lua::WorkflowScriptingModules(getLuaFactory(),
    //    NULL));

    somi::lua::Init(SomiLogger(somi::log::getFactory(), "somilua"), std::move(_ActiveScriptingModules));

    dcmReadImplPrivAttribMaxLengthAsSQ.set(true);
    dcmIgnoreParsingErrors.set(true);
    // fix problem with unexpected encoding from some modalities
    dcmAcceptUnexpectedImplicitEncoding.set(true);
    // fix incorrect delimitation items
    dcmReplaceWrongDelimitationItem.set(true);
    // fix UN private pixel tags conversion
    dcmEnableUnknownPixelDataVRConversion.set(true);
    dcmUseExplLengthPixDataForEncTS.set(true);

    registerCodecs();

    InitPgSQLPool();

    somi::data::InitSequences(getDBPath() + "sequence1");

    std::string storagesDatabaseConnection = g_propertiesManager->persistence().get_storagesDatabaseConnection().get().storagesDatabaseConnection;
    if (storagesDatabaseConnection.empty())
        storagesDatabaseConnection = "dbname=" VENDOR_SPECIFIC_DATABASE;

    /// UDT repository based on PSQL storage and memory cached registry (64MB, 24H, 60 seconds revalidation)
    somi::data::InitUDT(getDBPath() + "tables/",
        std::make_shared<somi::document::PgSQLStorage>(*(GetPgSQLPool()), storagesDatabaseConnection),
        std::make_shared<somi::document::MemoryCachedRegistry>(64 * 1024 * 1024, 24 * 60 * 60, 60),
        60);

    {
        somi::net::DicomSession session;
        somi::lua::Context ls(nullptr, somi::lua::getFactory());
        std::unique_ptr<somi::lua::Interpreter> dscr = somi::lua::getFactory()->allocate();
        if (!dscr)
        {
            OFLOG_FATAL(somiLogger, "Failed to initialise lua interpreter");
            app_result = 1;
            goto cleanup;
        }

        if (opt_exec_timeout)
            dscr->setExecutionTimeout(opt_exec_timeout);

        OFCondition cond = dscr->loadFile(opt_script_file);
        if (cond.bad())
        {
            OFLOG_FATAL(somiLogger, cond.text());
            app_result = 1;
            goto cleanup;
        }

        if (opt_input_hl7.length())
        {
            std::unique_ptr<somi::hl7::Message> hl7 = std::make_unique<somi::hl7::Message>();
            hl7->fromFile(opt_input_hl7);

            ls.data().insert(std::move(hl7), "hl7", 0);
        }

        if (opt_input_dicom.length())
        {
            std::unique_ptr<somi::data::object> dcmIn = std::make_unique<somi::data::object>();
            cond = dcmIn->readDicom(opt_input_dicom, true);

            if (cond.bad())
            {
                OFLOG_FATAL(somiLogger, "Can't open dicom file " << opt_input_dicom << ", " << cond.text());
                app_result = 1;
                goto cleanup;
            }

            ls.data().insert(std::move(dcmIn), "dicom", 0);
        }

        session.callingAE(opt_srcAE);
        session.callingHost(opt_srcHost);
        session.calledAE(opt_localAE);
        session.calledHost(opt_localAddr);
        session.calledPort(opt_localPort);

        cond = dscr->execute(ls);
        if (cond.bad())
        {
            OFLOG_FATAL(somiLogger, cond.text());
            app_result = 1;
            goto cleanup;
        }

        {
            std::unique_ptr<somi::data::object> dcmOut;

            ls.data().take(dcmOut, "dicom", 0);

            if (opt_output_dicom.length() && dcmOut)
            {
                cond = dcmOut->writeDicomWithCurrentTransferSyntax(opt_output_dicom);
                if (cond.bad())
                {
                    OFLOG_FATAL(somiLogger, "Can't save dicom file " << opt_output_dicom << ", " << cond.text());
                    app_result = 1;
                    goto cleanup;
                }
            }
        }

        {
            std::unique_ptr<somi::hl7::Message> hl7Out;

            ls.data().take(hl7Out, "hl7", 0);

            if (opt_output_hl7.length() && hl7Out)
            {
                hl7Out->toFile(opt_output_hl7);
            }
        }
    }

cleanup:
    if (g_propertiesManager)
    {
        g_propertiesManager->stop();
    }

    if (g_propertiesManager)
    {
        delete g_propertiesManager;
        g_propertiesManager = NULL;
    }

    if (g_propertiesStorage)
    {
        delete g_propertiesStorage;
        g_propertiesStorage = NULL;
    }

    somi::lua::Free();
    cleanupCodecs();

    somi::data::FreeUDT();
    FreePgSQLPool();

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
    CRYPTO_thread_cleanup();
#endif
#else
    OPENSSL_cleanup();
#endif

#ifdef HAVE_WINSOCK_H
    WSACleanup();
#endif

    // force to flush the sequence(s) state
    somi::data::getSequences()->flush();
    somi::log::Free();
    xmlCleanupParser();

    return app_result;
}
