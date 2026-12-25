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

// somi.cpp : Defines the entry point for the console application.
//
#include <somi/config.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/ofstream.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <somi/global_path.h>


#ifdef HAVE_GUSI_H
#include <GUSI.h>
#endif

#if defined(_MSC_VER)
#include <conio.h>
#endif

#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/dcmdata/cmdlnarg.h>
#include <somi/globals.h>
#include <somi/caps.h>
#include <somi/logfactory.h>
#include <somi/utils/utils.h>
#include <somi/utils/sysutils.h>
#include <somi/utils/random.h>
#include <somi/aes.h>
#include <somi/hl7.h>
#include <somi/dicom/nevtrptlst.h>
#include <somi/dicom/scudcm.h>
#include <somi/storages.h>
#include <somi/data/pgsql.h>
#include <somi/data/keyvalues.h>

#include "stacktrace.h"

#ifdef WIN32SERVICE
#ifndef WIN32
#error WIN32 only!
#endif

#include "win32/win32_service.h"
#endif


#ifndef _MSC_VER
#include <pwd.h>
#endif

#ifdef WITH_ZLIB
#include <zlib.h> /* for zlibVersion() */
#endif

#ifdef WITH_OPENSSL
#include <openssl/opensslv.h>
#endif

#ifndef _MSC_VER
#include <unistd.h>
#endif

#include <somi/webapi/webapi.h>
#include <thread>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <string>

#define SOMI_CONSOLE_APPLICATION "router"
#define SOMI_CONSOLE_DESCRIPTION "DICOM routing daemon"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" NSSOMI_VERSION_STRING " " NSSOMI_RELEASEDATE " $";

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;
static bool opt_daemon = false;
static bool opt_backtrace = true;
static bool opt_validate_storage = false;

static int opt_userid = -1;
static int opt_groupid = -1;

static OFCmdString opt_basepath;
static OFCmdSignedInt opt_ipcport = -1;
#ifndef _MSC_VER
static OFCmdString opt_ipcpath;
#endif

OFLogger somiGetLogger()
{
    static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);

    return somiLogger;
}

#ifndef _MSC_VER
int linux_kbhit(void)
{
    fd_set rfds;
    struct timeval tv;
    int retval;

    FD_ZERO(&rfds);
    FD_SET(0, &rfds);

    tv.tv_sec = 0;
    tv.tv_usec = 0;

    retval = select(1, &rfds, NULL, NULL, &tv);
    if (retval > 0)
    {
        return FD_ISSET(0, &rfds);
    }

    return 0;
}
#endif

static bool InitService()
{
#ifdef WIN32SERVICE
    char sysPath[_MAX_PATH * 2] = { 0 };
    GetServiceBasePath(sysPath);
    if (sysPath[0])
    {
        setBasePath(sysPath);
    }
#endif

    if (!opt_basepath.empty())
    {
        setBasePath(opt_basepath.c_str());
    }

    // Unused
    // int syslog = 0; /* change this if you want to use syslog */

    InitPgSQLPool();

#ifndef _MSC_VER
    if (!GlobalInit(opt_validate_storage, opt_debug, static_cast<int>(opt_ipcport), opt_ipcpath))
#else
    if (!GlobalInit(opt_validate_storage, opt_debug, static_cast<int>(opt_ipcport)))
#endif
        return false;

    somi::web::HTTPServer::init();

    return true;
}

static bool RunService()
{
    // активируем все хранилища если это еще не было сделано кем то из клиентов ранее
    somiLOG_NOTICE("Activating storages...");
    getStorageManager()->activate();

    somiLOG_NOTICE("Starting DICOM and HL7 servers...");

    // run all services here
    // --
    //

    getAES()->enableServices(true);
    getHL7()->enableServices(true);

    //    getDicomServiceManager()->addService(QIDO_DEVICE_INDEX, QIDO_DEVICE_AETITLE, QIDO_DEVICE_INTERFACE,
    //    QIDO_DEVICE_TCP_PORT, QIDO_DEVICE_TIMEOUT, QIDO_DEVICE_MAXPDU);

    uint64_t tws = getUpTimeSeconds();

    uint64_t time_to_check_events = tws + 30;

    uint64_t time_to_update_storage_stats = tws + 3;

    volatile bool script_session_checker_cancelled = false;
    std::binary_semaphore script_session_checker_signal(0);

    // start separate thread for memory sessions checking
    std::thread script_session_checker(
        [&script_session_checker_signal, &script_session_checker_cancelled]
        {
            while (!script_session_checker_cancelled)
            {
                // check scripting memory sessions every 30 minutes
                script_session_checker_signal.try_acquire_for(std::chrono::minutes(30));
                if (!script_session_checker_cancelled && somi::data::getKeyValues())
                    somi::data::getKeyValues()->checkObjects();
            }
        });
    somiVLOG_NOTICE("Going into main loop... [%u]", deGetHeapSize(true));

    while (!getMainLoopSemaphore().try_acquire())
    {
        deSleep(1000);

        if (opt_debug && !opt_daemon)
        {
            std::cout << "." << std::flush;
#ifndef _MSC_VER
            if (linux_kbhit())
#else
            if (_kbhit())
#endif
            {
                std::cout << "\nKey pressed, exiting...\n" << std::flush;
                break;
            }
            //        somiVLOG_WARN("Heap size %u bytes", deGetHeapSize(true));
        }

        uint64_t t = getUpTimeSeconds();

        if (time_to_check_events <= t)
        {
            getDicomEventManager()->checkObjects();
            time_to_check_events = t + 15 * 60;
        }

        if (time_to_update_storage_stats <= t)
        {
            getStorageManager()->updateStatistics();
            time_to_update_storage_stats = t + 3;
        }

        // getLicenseManager()->update(twe);
    }

    // stop scripting sessions checker
    script_session_checker_cancelled = true;
    script_session_checker_signal.release();
    script_session_checker.join();

    somiLOG_NOTICE("Main loop finished...");

    return true;
}

static bool FreeService()
{
    GlobalFree();

    somi::web::HTTPServer::free();

    FreePgSQLPool();

    return true;
}

#ifdef WIN32
#ifdef WIN32SERVICE
DWORD WINAPI ServiceWorkerThread(LPVOID /*lpParam*/)
{
    InitService();
    RunService();
    FreeService();

    return 0;
}

void ServiceStopWorkerThread()
{
    if (getMainLoopSemaphore())
        getMainLoopSemaphore()->post();
}
#endif
#endif

#ifndef _MSC_VER
static void term_signal_handler([[maybe_unused]] int signum)
{
    static int reentered = 0;

    somiLOG_WARN("TERM SIGNAL");

    if (reentered)
    {
        // force ourselves to go away now
        exit(-1);
    }
    reentered = 1;

    // exit the loop
    getMainLoopSemaphore().release();
}
#endif

int main(int argc, char* argv[])
{
    bool Fork = true;
    bool no_process_group = false;
    OFCmdString pidfile;

    somi::init_legacy_rand();

    OFStandard::initializeNetwork();

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    //    cmd.addParam("port", "tcp/ip port number to listen on", OFCmdParam::PM_Optional);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
        OFLog::addOptions(cmd);
        //        cmd.addOption("--verbose",                   "-v",       "verbose mode, print processing details");
        //        cmd.addOption("--debug",                     "-d",       "debug mode, print debug information");
        cmd.addOption("--daemon", "-b", "become daemon");
        cmd.addOption("--no-backtrace", "-t", "do not install internal exception handler");
        cmd.addOption("--pidfile", "-p", 1, "", "store process id in FILE");
#ifndef _MSC_VER
        cmd.addOption("--user", "-u", 1, "", "sets the user ID for NOVSYS program to run as");
#endif
        cmd.addOption(
            "--basepath", 1, "base path for config files, database, etc", "set base path for config files, database, etc");
        cmd.addOption("--ipcport", 1, "", "tcp/ip port number to listen on");
#ifndef _MSC_VER
        cmd.addOption("--ipcpath", 1, "", "filename to bind unix socket to");
#endif

#ifdef WIN32
#ifdef WIN32SERVICE
        cmd.addOption("--service", "-ss", "start as win32 service");
        cmd.addOption("--installservice", "-is", "install win32 service");
        cmd.addOption("--deleteservice", "-ds", "delete win32 service");
#endif
#endif
    }
    cmd.addGroup("storage options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--storage-validate", "+Sv", "validate an existing DICOM storage(s) and import lost studies");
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
#if !defined(WITH_ZLIB) && !defined(WITH_OPENSSL)
                COUT << " none" << OFendl;
#else
                COUT << OFendl;
#endif
#ifdef WITH_ZLIB
                COUT << "- ZLIB, Version " << zlibVersion() << OFendl;
#endif
#ifdef WITH_OPENSSL
                COUT << "- " << OPENSSL_VERSION_TEXT << OFendl;
#endif
                return 0;
            }
            if (cmd.findOption("--help"))
            {
#ifndef _MSC_VER
                app_normal_exit();
#endif
                app.printUsage();
            }
        }

        if (cmd.findOption("--verbose"))
            opt_verbose = true;

        if (cmd.findOption("--daemon"))
        {
            opt_daemon = true;
        }
        if (cmd.findOption("--debug"))
        {
            opt_debug = true;
        }
        if (cmd.findOption("--no-backtrace"))
        {
            opt_backtrace = false;
        }
        if (cmd.findOption("--pidfile"))
        {
            if (cmd.getValue(pidfile) != OFCommandLine::VS_Normal)
            {
                pidfile = "";
            }
        }
#ifndef _MSC_VER
        if (cmd.findOption("--user"))
        {
            OFCmdString username;
            if (cmd.getValue(username) != OFCommandLine::VS_Normal)
            {
                username = "";
                CERR << "Can't get user name to run as";
            }
            else
            {
                const struct passwd* userEntry = getpwnam(username.c_str());
                if (userEntry)
                {
                    opt_userid = static_cast<int>(userEntry->pw_uid);
                    opt_groupid = static_cast<int>(userEntry->pw_gid);
                }
            }
        }
#endif
        if (cmd.findOption("--storage-validate"))
        {
            opt_validate_storage = true;
        }
        OFLog::configureFromCommandLine(cmd, app);
    }

#ifndef _MSC_VER
    umask(027);
    if (opt_daemon)
    {
        become_daemon(Fork, no_process_group);
        somiVLOG_WARN("daemonized to process pid %d", sys_getpid());
    }

    if (opt_userid >= 0)
    {
        somi_init_capabilities(opt_userid, opt_groupid);
    }
#endif

    if (cmd.findOption("--basepath"))
    {
        if (cmd.getValue(opt_basepath) != OFCommandLine::VS_Normal)
        {
            opt_basepath = "";
        }
    }

    if (cmd.findOption("--ipcport"))
    {
        if (cmd.getValueAndCheckMinMax(opt_ipcport, 1, 65535) != OFCommandLine::VS_Normal)
        {
            opt_ipcport = -1;
        }
    }

#ifndef _MSC_VER
    if (cmd.findOption("--ipcpath"))
    {
        if (cmd.getValue(opt_ipcpath) != OFCommandLine::VS_Normal)
        {
            opt_ipcpath = "";
        }
    }
#endif

    if (pidfile.length())
    {
        FILE* fpidfile = fopen(pidfile.c_str(), "w");
        if (!fpidfile)
        {
            CERR << "Can't store my pid to '" << pidfile << "'" << OFendl;
        }
        else
        {
            fprintf(fpidfile, "%d", getpid());
            fclose(fpidfile);
        }
    }
#ifndef _MSC_VER
    ::signal(SIGTERM, term_signal_handler);
    ::signal(SIGPIPE, SIG_IGN);
    ::signal(SIGCHLD, SIG_IGN);

    if (opt_backtrace)
        print_stack_on_segfault();
#endif

#ifdef WIN32SERVICE
    bool service = false;

    if (cmd.findOption("--service"))
    {
        opt_daemon = true;
        StartDcmWin32Service();
        service = true;
    }

    if (cmd.findOption("--installservice"))
    {
        InstallDcmWin32Service();
        service = true;
    }

    if (cmd.findOption("--deleteservice"))
    {
        DeleteDcmWin32Service();
        service = true;
    }

    // In case of service we have another routine to run
    if (!service)
    {
#endif
        somi::dicom::scudcm::initFSM();

        InitService();
        RunService();
        FreeService();
#ifdef WIN32SERVICE
    }
#endif

    OFStandard::shutdownNetwork();

#ifndef _MSC_VER
    app_normal_exit();
#endif

    return 0;
}
