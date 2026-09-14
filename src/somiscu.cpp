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
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <somi/dicom/scu.h>
#include <somi/net/address.h>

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
#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/logfactory.h>
#include <somi/logger/library.h>
#include <somi/classes.h>
#include <somi/dicom/scuweb.h>
#include <somi/global_path.h>
#include <somi/properties/man.h>
#include <somi/properties/json_storage.h>

#ifdef WITH_OPENSSL
#include <openssl/opensslv.h>
#endif

#include <memory>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>

#ifndef APP_VERSION
#define APP_VERSION "1.0.3"
#endif
#define APP_RELEASEDATE "2026"

#define SOMI_CONSOLE_APPLICATION "somiscu"
#define SOMI_CONSOLE_DESCRIPTION "Novsys Web Device Validator"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;
static Uint32 opt_exec_timeout = 5;

static somi::net::Address opt_dstAddress;

static std::string opt_localAE = "somiscu";

static OFCmdString opt_basepath;
static OFCmdString opt_service;
static OFCmdString opt_filename;
static OFCmdString opt_storage;
static OFCmdString opt_token;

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

static somi::props::Manager* g_propertiesManager = NULL;
static somi::props::JsonStorage* g_propertiesStorage = NULL;

somi::props::Manager* getPropertiesManager()
{
    return g_propertiesManager;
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

#else

#ifdef HAVE_IO_H
#include <io.h>
#endif

#include <dcmtk/ofstd/ofstream.h>

void prepareCmdLineArgs(int& /* argc */, char** /* argv */, const char* /* progname */)
{
#ifdef _MSC_VER
#ifndef DCMTK_GUI
#ifndef __CYGWIN__
    /* Map stderr onto stdout (cannot redirect stderr under windows).
     * Remove any buffering (windows uses a 2k buffer for stdout when not
     * writing to the console.  since dcmtk uses mixed stdout, stderr
     * cout and cerr, this results in _very_ mixed up output).
     */

    /* duplicate the stderr file descriptor be the same as stdout */
    close(fileno(stderr));
    int fderr = dup(fileno(stdout));
    if (fderr != fileno(stderr))
    {
        OFLOG_FATAL(somiLogger, "INTERNAL ERROR: cannot map stderr to stdout: " << strerror(errno));
    }

#ifndef NO_IOS_BASE_ASSIGN
    /* make cout refer to cerr. This does not work with all iostream implementations :-( */
    cout = cerr;
#endif

    /* make stdout the same as stderr */
    *stdout = *stderr;

#ifndef __BORLANDC__ /* setvbuf on stdout/stderr does not work with Borland C++ */
    /* make sure the buffering is removed */
    if (setvbuf(stdout, nullptr, _IONBF, 0) != 0)
    {
        OFLOG_FATAL(somiLogger, "INTERNAL ERROR: cannot unbuffer stdout: " << strerror(errno));
    }
    if (setvbuf(stderr, nullptr, _IONBF, 0) != 0)
    {
        OFLOG_FATAL(somiLogger, "INTERNAL ERROR: cannot unbuffer stderr: " << strerror(errno));
    }
#endif               /* __BORLANDC__ */
#endif
#endif
#endif

    /* no need to process the arguments */
}

#endif

#include <list>
#include <map>
#include <string>

class dcmScuCheckEngine
{
    std::string _dstAddr;
    std::string _service;
    std::string _storage;
    std::string _filename;
    std::string _token;

    Uint32 _timeout;
    bool _stop;
    bool _onlyVerification;

    OFCondition checkService() const;

protected:
    typedef STD_NAMESPACE list<STD_NAMESPACE string> tListTransferSyntaxes;
    typedef STD_NAMESPACE map<STD_NAMESPACE string, tListTransferSyntaxes> tMapSOPClasses;

    tMapSOPClasses sopClasses;
    int pdu_size;
    OFCondition lastCond;

public:
    dcmScuCheckEngine(const somi::net::Address& dstAddr,
        const std::string& service,
        const std::string& storage,
        const std::string& filename,
        const std::string& token,
        Uint32 timeout)
    : _dstAddr(dstAddr)
    , _service(service)
    , _storage(storage)
    , _filename(filename)
    , _token(token)
    , _timeout(timeout)
    , _stop(false)
    , _onlyVerification(true)
    , pdu_size(0)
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
    virtual void onProgress([[maybe_unused]] int percent)
    {
    }
    virtual void onStop()
    {
    }
};

//////////////////////////////////////////////////////////////////////////
bool savePayload(const char* sName, const char* pData, size_t nSize)
{
    std::ifstream infile(sName);
    if (infile.good())
    {
        printf("File : %s EXISTS", sName);
        infile.close();
        if (remove(sName) == 0)
        {
            printf("file deleted %s", sName);
        }
        else
        {
            printf("FAILED to delete %s", sName);
            return false;
        }
    }

    std::ofstream out(sName, std::ios::out | std::ios::app | std::ios::binary);
    if (!out.is_open())
    {
        printf("Failed to create file : %s", sName);
        return false;
    }

    out.write(pData, nSize);
    out.close();
    return true;
}

class SomiDcmFindSCUCheckCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    SomiDcmFindSCUCheckCallback(int cancelAfterNResponses) : cancelAfterNResponses_(cancelAfterNResponses)
    {
        setLogPrefix("WebSCUcheck");
    }

    void callback([[maybe_unused]] T_DIMSE_C_FindRQ* request,
        int responseCount,
        [[maybe_unused]] T_DIMSE_C_FindRSP* rsp,
        DcmDataset* responseIdentifiers) override
    {
        if (opt_debug)
        {
            printf("Response : %d items\n", responseCount);
            if (responseIdentifiers)
            {
                const char* qrLevel = nullptr;
                if (responseIdentifiers->findAndGetString(DCM_QueryRetrieveLevel, qrLevel).bad() || !strlen(qrLevel))
                {
                    qrLevel = "STUDY";
                }

                printf("Response type : %s\n", qrLevel == nullptr ? "Unknown" : qrLevel);
            }
        }
    }

private:
    /// if non-negative, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
#if defined(__clang__)
    [[maybe_unused]]
#endif
    int cancelAfterNResponses_;
};

class CloudCallback : public SomiDcmGetSCUCallback, public SomiLogger
{
public:
    CloudCallback();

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

private:
};

CloudCallback::CloudCallback() : SomiDcmGetSCUCallback()
{
}

void CloudCallback::callbackData(const char* pData, size_t nSize)
{
    _somiVLOG_INFO("callbackData %d bytes\n", (int) nSize);

    savePayload(opt_filename.c_str(), pData, nSize);
}

void CloudCallback::callback(
    [[maybe_unused]] T_DIMSE_C_GetRQ* request, int responseCount, [[maybe_unused]] T_DIMSE_C_GetRSP* rsp)
{
    // dump response number
    _somiVLOG_INFO("Get Response %d", responseCount);
}

void CloudCallback::callbackSubOp([[maybe_unused]] T_ASC_Association* assoc,
    [[maybe_unused]] T_ASC_PresentationContextID presID,
    [[maybe_unused]] T_DIMSE_C_StoreRQ* request,
    [[maybe_unused]] T_DIMSE_BlockingMode blockMode,
    [[maybe_unused]] int timeout)
{
    _somiLOG_INFO("Get SubOp request");
}

class CloudListCallback : public SomiDcmWebListCallback
{
public:
    /// default constructor
    CloudListCallback(int cancelAfterNResponses);

    /** callback method that is called once for each incoming C-FIND-RSP message.
     *  @param responseCount number of current response
     *  @param response dataset of incoming response
     */
    void callback(int responseCount, std::string& response) override;
};

CloudListCallback::CloudListCallback(int cancelAfterNResponses) : SomiDcmWebListCallback(cancelAfterNResponses)
{
}

void CloudListCallback::callback(int responseCount, std::string& response)
{
    if (opt_debug)
    {
        printf("Response#%d :\n %s\n", responseCount, response.c_str());
    }
}

//////////////////////////////////////////////////////////////////////////

OFCondition dcmScuCheckEngine::checkService() const
{
    somi::dicom::scu_context ctx(getWorkPath());

    std::unique_ptr<somi::dicom::scu> scu
        = somi::dicom::scu::createSCU(opt_dstAddress.scheme().typeof(), SomiLogger(), std::move(ctx));

    if (scu == nullptr)
        return EC_MemoryExhausted;

#if 0
    if (_token != nullptr)
    {
        std::string token = _token;
        scu->setAccessToken(token);
    }
#endif

    OFCondition cond = EC_NotYetImplemented;

#if 0
    OFCondition cond = scu->open(somi::net::Address(_dstAE, ""),
        somi::net::Address(somi::net::Scheme::Type::any, _dstAE, "", ""),
        _timeout,
        ASC_MAXIMUMPDUSIZE,
        0,
        0);
#endif

    if (cond.bad())
    {
        COUT << OFendl << "scu->open FAILED " << OFendl;
        return cond;
    }

    cond = EC_Normal;

    // services
    if (opt_service == "echo")
    {
        cond = scu->echo();

        if (opt_verbose)
        {
            // std::string rsp = scu->getResponse();
            // printf("Response :\n%s\n", rsp.c_str());
        }
    }
    else if (opt_service == "store")
    {
        if (opt_filename.empty())
        {
            COUT << OFendl << "invalid or empty filename" << OFendl;
            cond = EC_IllegalParameter;
        }
        else
        {
            cond = scu->storeFile(opt_filename);
            if (opt_verbose)
            {
                //        std::string rsp = scu->getResponse();
                //        printf("Response :\n%s\n", rsp.c_str());

                // check statistics
                uint64_t bytesSent = 0;
                uint64_t bytesReceived = 0;

                scu->getPeerStatistics(&bytesReceived, &bytesSent);
                printf("\nBytes sent : %llu, Bytes received : %llu \n",
                    (unsigned long long int) bytesSent,
                    (unsigned long long int) bytesReceived);
            }
        }
    }
    else if (opt_service == "get")
    {
        if (opt_filename.empty())
        {
            COUT << OFendl << "invalid or empty filename" << OFendl;
            cond = EC_IllegalParameter;
        }
        else
        {
            CloudCallback Callback;
            DcmDataset items;
            std::string cgetSOPClassUID = UID_GETStudyRootQueryRetrieveInformationModel;

            if (items.putAndInsertString(DCM_MediaStorageSOPInstanceUID, opt_filename.c_str()).bad())
            {
                printf("Invalid filename : %s\n", opt_filename.c_str());
            }
            cond = scu->getSCU(items, cgetSOPClassUID, T_DIMSE_Priority::DIMSE_PRIORITY_MEDIUM, &Callback);
            if (opt_verbose)
            {
                // std::string rsp = scu->getResponse();
                // printf("Response :\n%s\n", rsp.c_str());
            }
        }
    }
#if 0
    else if (opt_service == "delete")
    {
        if (opt_filename.empty())
        {
            COUT << OFendl << "invalid or empty name" << OFendl;
            cond = EC_IllegalParameter;
        }
        else
        {
            somi::list lSrc;
            somi::list lDone;
            somi::list lFailed;
            cond = scu->remove(lSrc, lDone, lFailed);
            if (opt_verbose)
            {
                //std::string rsp = scu->getResponse();
                //printf("Response :\n%s\n", rsp.c_str());
            }
        }
    }
#endif
    else if (opt_service == "find")
    {
        if (opt_filename.empty())
        {
            COUT << OFendl << "Warning: invalid or empty name. Will use *." << OFendl;
        }
        opt_filename = "*";
        SomiDcmFindSCUCheckCallback callback(0);
        DcmDataset items;

        items.putAndInsertString(DCM_QueryRetrieveLevel, "STUDY");
        cond = scu->findSCU(items,
            UID_FINDStudyRootQueryRetrieveInformationModel,
            T_DIMSE_Priority::DIMSE_PRIORITY_MEDIUM,
            -1,
            nullptr,
            &callback);
        if (cond == EC_Normal)
        {
            printf("OK\n");
        }
        if (opt_verbose)
        {
            // std::string rsp = scu->getResponse();
            // printf("Response :\n%s\n", rsp.c_str());
        }
    }
#if 0
    else if (opt_service == "list")
    {
        if (opt_filename.empty())
        {
            COUT << OFendl << "Warning: invalid or empty bucket name. Will use /" << OFendl;
        }
        CloudListCallback callback(0);

        cond = scu->list(opt_filename, -1, &callback);
        if (cond == EC_Normal)
        {
            printf("OK\n");
        }
        if (opt_verbose)
        {
            std::string rsp = scu->getResponse();
            printf("Response :\n%s\n", rsp.c_str());
        }
    }
#endif
    else
    {
        COUT << OFendl << "invalid service - " << opt_service << OFendl;
    }

    return cond;
}

OFCondition dcmScuCheckEngine::Run()
{
    onStart();

    // clear data
    _stop = false;

    // check verification
    lastCond = checkService();

    onStop();
    return lastCond;
}

int main(int argc, char* argv[])
{
    int app_result = 0;

#ifdef HAVE_WINSOCK_H
    WSAData winSockData;
    /* we need at least version 1.1 */
    WORD winSockVersionNeeded = MAKEWORD(1, 1);
    WSAStartup(winSockVersionNeeded, &winSockData);
#endif

    std::srand((unsigned int) time(0));
    somi::log::Init("", getLogsPath(), SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF, "somiscu", false);

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("type", "remote storage type gcs, gch, stow");
    cmd.addParam("service", "service class : echo, delete, find, get, store, list");
    cmd.addParam("file", "dicom file", OFCmdParam::PM_Optional);
    cmd.addParam("storage", "bucket or dataset/dicomstore name", OFCmdParam::PM_Optional);
    cmd.addParam("token", "token file name", OFCmdParam::PM_Optional);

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

        if (cmd.findOption("--verbose"))
            opt_verbose = true;
        if (cmd.findOption("--debug"))
            opt_debug = true;
        OFLog::configureFromCommandLine(cmd, app);

        // command line parameters
        {
            std::string dstAddress_;
            cmd.getParam(1, dstAddress_);
            opt_dstAddress = somi::net::Address(dstAddress_);
        }
        cmd.getParam(2, opt_service);
        cmd.getParam(3, opt_filename);
        cmd.getParam(4, opt_storage);
        cmd.getParam(5, opt_token);

        if (cmd.findOption("--timeout"))
        {
            OFCmdSignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 1));
            if (opt_timeout > 1)
                opt_exec_timeout = opt_timeout;
        }
    }

    if (!opt_basepath.empty())
    {
        setBasePath(opt_basepath.c_str());
    }

    if (opt_exec_timeout > 0)
        dcmConnectionTimeout.set(opt_exec_timeout);

    somi::log::getFactory()->setFilter(DELL_debug);

    g_propertiesManager = new somi::props::Manager();
    g_propertiesManager->start();

    g_propertiesStorage = new somi::props::JsonStorage(g_propertiesManager->persistence(), getConfPath());
    g_propertiesStorage->open(true);

    g_propertiesStorage->read();

    // fix parameters for echo mode
    if (opt_service == "echo")
    {
        // somiscu stow echo url token
        // somiscu gch echo project token
        // somiscu gcs echo project token
        opt_token = opt_storage;
        opt_storage = opt_filename;
        opt_filename = "";
    }

    // DEBUG
    // fprintf( stderr, "opt_destinationType - %s\n", opt_destinationType.c_str());
    // fprintf( stderr, "opt_service - %s\n", opt_service.c_str());
    // fprintf( stderr, "opt_filename - %s\n", opt_filename.c_str());
    // fprintf( stderr, "opt_storage - %s\n", opt_storage.c_str());
    // fprintf( stderr, "opt_token - %s\n", opt_token.c_str());

    dcmScuCheckEngine engine(
        opt_dstAddress, opt_service.c_str(), opt_storage.c_str(), opt_filename.c_str(), opt_token.c_str(), opt_exec_timeout);

    OFCondition cond = engine.Run();

    if (cond == EC_Normal)
    {
        fprintf(stderr, "OK\n");
    }
    else
    {
        fprintf(stderr, "ERROR - %s\n", cond.text());
    }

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

#ifdef HAVE_WINSOCK_H
    WSACleanup();
#endif
    somi::log::Free();

    return app_result;
}
