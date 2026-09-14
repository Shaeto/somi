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

#ifndef _MSC_VER
#include <termios.h>
#include <unistd.h>
#endif
#include <stdio.h>
#include <fcntl.h>

#include <somi/config.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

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
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/oflog/oflog.h>

#include <dcmtk/dcmdata/dcfilefo.h>

#include <somi/dcmscu.h>
#include <somi/enums.h>
#include <somi/logfactory.h>

#include <filesystem>

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2013"

#define SOMI_CONSOLE_APPLICATION "dcmcommit"
#define SOMI_CONSOLE_DESCRIPTION "Novsys Commitment status requestor"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);
;

#define SHORTCOL 4
#define LONGCOL 21

deLogStorage* g_somiLog = NULL;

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

static deLogStorageFactory* g_logFactory = NULL;

deLogStorageFactory* getLogStorageFactory()
{
    return g_logFactory;
}

const std::string& getWorkPath()
{
    return g_strWorkPath;
}

const std::string& getConfPath()
{
    return g_strConfigPath;
}

const std::string& getCertsPath()
{
    return g_strCertsPath;
}

const std::string& getLogsPath()
{
    return g_strLogsPath;
}

const std::string& getDBPath()
{
    return g_strDbPath;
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
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0)
    {
        OFLOG_FATAL(somiLogger, "INTERNAL ERROR: cannot unbuffer stdout: " << strerror(errno));
    }
    if (setvbuf(stderr, NULL, _IONBF, 0) != 0)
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

/* default application titles */
#define APPLICATIONTITLE "COMMSCU"
#define PEERAPPLICATIONTITLE "ANY-SCP"

int main(int argc, char* argv[])
{
    int app_result = 0;

    bool opt_verbose = false;
    bool opt_debug = false;
    Uint32 opt_exec_timeout = 0;
    int opt_acse_timeout = 30;
    int opt_dimse_timeout = 30;
    std::string opt_input_dicom;
    const char* opt_peer = NULL;
    OFCmdUnsignedInt opt_port = 104;
    const char* opt_peerTitle = PEERAPPLICATIONTITLE;
    const char* opt_ourTitle = APPLICATIONTITLE;
    OFCmdUnsignedInt opt_maxReceivePDULength = ASC_DEFAULTMAXPDU;

    char tempstr[20];

#ifdef HAVE_GUSI_H
    /* needed for Macintosh */
    GUSISetup(GUSIwithSIOUXSockets);
    GUSISetup(GUSIwithInternetSockets);
#endif

#ifdef HAVE_WINSOCK_H
    WSAData winSockData;
    /* we need at least version 1.1 */
    WORD winSockVersionNeeded = MAKEWORD(1, 1);
    WSAStartup(winSockVersionNeeded, &winSockData);
#endif

    srand((unsigned int) time(0));

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("peer", "hostname of DICOM peer");
    cmd.addParam("port", "tcp/ip port number of peer");

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);

        OFLog::addOptions(cmd);
    }

    cmd.addGroup("network options:");
    cmd.addSubGroup("application entity titles:");
    std::string opt1 = "set my calling AE title (default: ";
    opt1 += APPLICATIONTITLE;
    opt1 += ")";
    cmd.addOption("--aetitle", "-aet", 1, "[a]etitle: string", opt1.c_str());
    std::string opt2 = "set called AE title of peer (default: ";
    opt2 += PEERAPPLICATIONTITLE;
    opt2 += ")";
    cmd.addOption("--call", "-aec", 1, "[a]etitle: string", opt2.c_str());

    cmd.addSubGroup("other network options:");
    cmd.addOption("--timeout", "-to", 1, "[s]econds: integer (default: unlimited)", "timeout for connection requests");
    cmd.addOption("--acse-timeout", "-ta", 1, "[s]econds: integer (default: 30)", "timeout for ACSE messages");
    cmd.addOption("--dimse-timeout", "-td", 1, "[s]econds: integer (default: unlimited)", "timeout for DIMSE messages");

    std::string opt3 = "set max receive pdu to n bytes (default: ";
    sprintf(tempstr, "%ld", OFstatic_cast(long, ASC_DEFAULTMAXPDU));
    opt3 += tempstr;
    opt3 += ")";
    std::string opt4 = "[n]umber of bytes: integer (";
    sprintf(tempstr, "%ld", OFstatic_cast(long, ASC_MINIMUMPDUSIZE));
    opt4 += tempstr;
    opt4 += "..";
    sprintf(tempstr, "%ld", OFstatic_cast(long, ASC_MAXIMUMPDUSIZE));
    opt4 += tempstr;
    opt4 += ")";
    cmd.addOption("--max-pdu", "-pdu", 1, opt4.c_str(), opt3.c_str());

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, SOMI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv))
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

        cmd.getParam(1, opt_peer);
        app.checkParam(cmd.getParamAndCheckMinMax(2, opt_port, 1, 65535));

        OFLog::configureFromCommandLine(cmd, app);

        if (cmd.findOption("--aetitle"))
            app.checkValue(cmd.getValue(opt_ourTitle));
        if (cmd.findOption("--call"))
            app.checkValue(cmd.getValue(opt_peerTitle));

        if (cmd.findOption("--timeout"))
        {
            OFCmdSignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 1));
            dcmConnectionTimeout.set(OFstatic_cast(Sint32, opt_timeout));
        }

        if (cmd.findOption("--acse-timeout"))
        {
            OFCmdSignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 1));
            opt_acse_timeout = OFstatic_cast(int, opt_timeout);
        }

        if (cmd.findOption("--dimse-timeout"))
        {
            OFCmdSignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMin(opt_timeout, 1));
            opt_dimse_timeout = OFstatic_cast(int, opt_timeout);
        }

        if (cmd.findOption("--max-pdu"))
            app.checkValue(cmd.getValueAndCheckMinMax(opt_maxReceivePDULength, ASC_MINIMUMPDUSIZE, ASC_MAXIMUMPDUSIZE));

        if (cmd.findOption("--input-dicom"))
        {
            app.checkValue(cmd.getValue(opt_input_dicom));
        }
    }

#ifdef _MSC_VER
    g_strBasePath = "d:\\" VENDOR_SPECIFIC_PATH "\\";
#else
    g_strBasePath = "/var/" VENDOR_SPECIFIC_PATH "/";
#endif

    const char* db_path = getenv("MEDICAL_ROUTER_DB_PATH");
    if (!db_path || !strlen(db_path))
    {
#ifdef _MSC_VER
        g_strDbPath = g_strBasePath + "db" + std::filesystem::path::preferred_separator;
#else
        g_strDbPath = "/var/lib/" VENDOR_SPECIFIC_PATH "/";
#endif
    }
    else
    {
        g_strDbPath = db_path;
        if (g_strDbPath[g_strDbPath.length() - 1] != std::filesystem::path::preferred_separator)
        {
            g_strDbPath += std::filesystem::path::preferred_separator;
        }
    }

#ifdef _MSC_VER
    g_strWorkPath = g_strDbPath + "work" + std::filesystem::path::preferred_separator;

    g_strLogsPath = g_strDbPath + "logs" + std::filesystem::path::preferred_separator;

    g_strConfigPath = g_strDbPath + "conf" + std::filesystem::path::preferred_separator;

    g_strCertsPath = g_strDbPath + "pki" + std::filesystem::path::preferred_separator;
#else
    g_strWorkPath = "/var/" VENDOR_SPECIFIC_PATH "/work/";

    g_strLogsPath = "/var/log/" VENDOR_SPECIFIC_PATH "/";

    g_strConfigPath = g_strDbPath + "conf";
    g_strConfigPath += std::filesystem::path::preferred_separator;

    g_strCertsPath = g_strDbPath + "pki";
    g_strCertsPath += std::filesystem::path::preferred_separator;
#endif

    g_logFactory = new deLogStorageFactory(g_strLogsPath);
    g_somiLog = g_logFactory->getLogStorage("dcmcommit");

    somi::list objects, s, f;
    somi::dicom::scu scu;

    g_somiLog->setFilter(DELL_debug);

    scu.setLogStorage(g_somiLog);

    scu.open(opt_ourTitle, opt_peerTitle, NULL, opt_peer, opt_port, -1, 30, opt_maxReceivePDULength, -1, -1);
    if (scu.createAssociation().good() && scu.addCommitContext().good() && scu.requestAssociation().good())
    {
        for (int i = 0; i < 100; i++)
        {
            char uid[128];

            dcmGenerateUniqueIdentifier(uid);
            objects.Add(uid, UID_CTImageStorage, true);
        }
        if (1)
        {
            objects.Clear();
            objects.Add("1.2.643.2.133.3.3666895946.8084.1396942925.1029.6.5.4.3.0", "1.2.840.10008.5.1.4.1.1.7");
            objects.Add("1.2.643.2.133.3.408907454.4956.1395135575.572", "1.2.840.10008.5.1.4.1.1.7");
        }
        OFCondition cond = scu.commitSCU(false, "1.2.3.4.5.6", objects, s, f);
        if (cond.bad())
        {
            fprintf(stderr, "Failed to complete dicom commitment request: %s", cond.text());
        }

        if (s.GetCount())
        {
            printf("List of confirmed instances:\n");
            char *name, *value;

            s.Start();
            while (s.Next(&name, &value))
            {
                printf("S %s=%s\n", name, value);
            }
        }

        if (f.GetCount())
        {
            printf("List of failed instances:\n");
            char *name, *value;

            f.Start();
            while (f.Next(&name, &value))
            {
                printf("S %s=%s\n", name, value);
            }
        }
    }

#ifdef HAVE_WINSOCK_H
    WSACleanup();
#endif

    return app_result;
}
