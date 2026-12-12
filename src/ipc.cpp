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
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofthread.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>

#ifdef HAVE_WINSOCK_H
#include <winsock2.h>
#include <process.h>
#else
#include <unistd.h>
#endif

#ifdef HAVE_GUSI_H
#include <GUSI.h>
#endif

#ifdef _MSC_VER
#include <conio.h>
#endif

#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/oflog/oflog.h>
#include <somi/socket.h>
#include <somi/ipc.h>
#include <somi/ipcserver.h>
#include <somi/ipcman.h>
#include <somi/dcmipc.h>
#include <somi/utils/utils.h>
#include <somi/utils/sysutils.h>
#include <sys/stat.h>
#include <memory>
#include <list>
#include <ostream>
#include <semaphore>
#include <string>

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2010"

#define SOMI_CONSOLE_APPLICATION "ipcman"
#define SOMI_CONSOLE_DESCRIPTION "IPC Manager"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;
static bool opt_daemon = false;
static OFCmdSignedInt opt_ipcport = -1;
#ifndef _MSC_VER
static OFCmdString opt_ipcpath;
#endif

static std::binary_semaphore g_mainLoopSemaphore(0);

OFLogger somiGetLogger()
{
    return somiLogger;
}

#ifdef HAVE_EMPTY_ARGC_ARGV

#include <dcmtk/ofstd/ofstream.h>

void prepareCmdLineArgs(int& argc, char* argv[], const char* progname)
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
        OFLOG_ERROR(somiLogger, "INTERNAL ERROR: cannot map stderr to stdout: " << strerror(errno));
    }

#ifndef NO_IOS_BASE_ASSIGN
    /* make cout refer to cerr. This does not work with all iostream implementations :-( */
#ifndef _MSC_VER
    cout = cerr;
#endif
#endif

    /* make stdout the same as stderr */
    *stdout = *stderr;

#ifndef __BORLANDC__ /* setvbuf on stdout/stderr does not work with Borland C++ */
    /* make sure the buffering is removed */
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0)
    {
        OFLOG_ERROR(somiLogger, "INTERNAL ERROR: cannot unbuffer stdout: " << strerror(errno));
    }
    if (setvbuf(stderr, NULL, _IONBF, 0) != 0)
    {
        OFLOG_ERROR(somiLogger, "INTERNAL ERROR: cannot unbuffer stderr: " << strerror(errno));
    }
#endif               /* __BORLANDC__ */
#endif
#endif
#endif

    /* no need to process the arguments */
}

#endif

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

class SomiIPCManager : public OFThread
{
public:
    SomiIPCManager(SomiIPCEventManager& m, bool _unixSocket)
    : m_work_done(false)
    , m_cancelled(false)
    , man(m)
    , m_tcpPort(IPCPORT)
    , m_unixPath(IPCADDRESS)
    {
        this->unixSocket = _unixSocket;
    }

    void cancelWork()
    {
        m_cancelled = true;
    }

    bool workCancelled() const
    {
        return m_cancelled;
    }

    void setTcpPort(unsigned int tcpPort)
    {
        m_tcpPort = tcpPort;
    }

#ifndef _MSC_VER
    void setUnixPath(std::string_view unixPath)
    {
        m_unixPath = unixPath;
    }
#endif

    virtual ~SomiIPCManager(void)
    {
        unlink(m_unixPath.c_str());
    }

protected:
private:
    bool m_work_done;
    volatile bool m_cancelled;
    SomiIPCEventManager& man;
    bool unixSocket;
    std::list<std::unique_ptr<SomiIPCServer>> m_servers;

    unsigned int m_tcpPort;
    std::string m_unixPath;

    void run() override
    {
        SomiTCPSocket s;

        DCMIPC_WARN((unixSocket ? "Unix Domain" : "TCP Domain")
            << " socket [" << (unixSocket ? m_unixPath : std::to_string(m_tcpPort)) << "] IPC server started");

        while (!workCancelled())
        {
            if (!s.connected())
            {
                if (!unixSocket)
                {
                    if (!s.create(m_tcpPort, false))
                    {
                        DCMIPC_ERROR("Failed to create TCP socket");
                        s.close();
                    }
                    else if (!s.listen())
                    {
                        DCMIPC_ERROR("Failed to listen on TCP socket");
                        s.close();
                    }
                }
                else
                {
#ifndef _MSC_VER
                    if (!s.create(m_unixPath.c_str(), false))
                    {
                        DCMIPC_ERROR("Failed to create UNIX socket");
                        s.close();
                    }
                    else if (!s.listen())
                    {
                        DCMIPC_ERROR("Failed to listen on UNIX socket");
                        s.close();
                    }
#else
                    DCMIPC_ERROR("Unable to create UNIX socket on Windows platform");
                    s.close();
#endif
                }
            }

            if (!s.connected())
            {
                deSleep(1000);
            }
            else
            {
                if (s.waitConnection(350))
                {
                    if (s.accept())
                    {
                        SomiIPCServer* server = new SomiIPCServer(s, man);
                        server->start();

                        m_servers.emplace_back(server);

                        DCMIPC_INFO("New server-clerk " << std::hex << static_cast<void*>(server) << " is started [" << std::dec
                                                        << deGetHeapSize(true) << "]");
                    }
                }
            }

            for (auto it = m_servers.begin(); it != m_servers.end();)
            {
                SomiIPCServer* ptr = it->get();

                if (ptr->workDone())
                {
                    ptr->join();
                    std::string ptr_name = ptr->getName();
                    DCMIPC_INFO("Server-clerk " << std::hex << static_cast<void*>(ptr) << " " << ptr_name << " is destroyed ["
                                                << std::dec << deGetHeapSize(true) << "]");
                    it = m_servers.erase(it);
                    continue;
                }
                it++;
            }
        }

        for (const auto& ptr : m_servers)
        {
            if (!ptr->workDone())
            {
                ptr->cancelWork();
                ptr->join();
            }
            const std::string& ptr_name = ptr->getName();
            DCMIPC_INFO("Server-clerk " << std::hex << static_cast<void*>(ptr.get()) << " " << ptr_name << " is destroyed ["
                                        << std::dec << deGetHeapSize(true) << "]");
        }
        m_servers.clear();

        DCMIPC_WARN(
            (unixSocket ? "Unix DOMAIN" : "TCP Domain") << " socket IPC server stopped [" << deGetHeapSize(true) << "]");
    }
};

#ifndef _MSC_VER
static void term_signal_handler([[maybe_unused]] int signum)
{
    static int reentered = 0;

    OFLOG_WARN(somiLogger, "TERM SIGNAL");

    if (reentered)
    {
        // force ourselves to go away now
        exit(-1);
    }
    reentered = 1;

    // exit the loop
    g_mainLoopSemaphore.release();
}
#endif

static bool InitService()
{
    return true;
}

static bool RunService()
{
    OFLOG_WARN(somiLogger, "Starting IPC manager");

    // run all services here
    // --
    //

    SomiIPCEventManager m;

    m.start();

#ifndef _MSC_VER
    SomiIPCManager man(m, true);

    if (opt_ipcport > 0)
        man.setTcpPort(static_cast<unsigned int>(opt_ipcport));
    if (!opt_ipcpath.empty())
        man.setUnixPath(opt_ipcpath);
#else
    SomiIPCManager man(m, false);

    if (opt_ipcport > 0)
        man.setTcpPort(static_cast<unsigned int>(opt_ipcport));
#endif

    man.start();
    OFLOG_INFO(somiLogger, "Going into main loop...");

    while (!g_mainLoopSemaphore.try_acquire())
    {
        deSleep(1000);

#ifdef _DEBUG
        if (!opt_daemon)
        {
#else
        if (opt_debug && !opt_daemon)
        {
#endif
            printf(".");
            fflush(stdout);
#ifndef _MSC_VER
            if (linux_kbhit())
#else
            if (kbhit())
#endif
            {
                printf("\nKey pressed, exiting...\n");
                break;
            }
            //        somiVLOG_WARN("Heap size %u bytes", deGetHeapSize(true));
        }
    }

    man.cancelWork();

    man.join();

    m.cancelWork();
    m.join();

    OFLOG_INFO(somiLogger, "Main loop finished...");

    return true;
}

static bool FreeService()
{
    return true;
}

int main(int argc, char* argv[])
{
    bool Fork = true;
    bool no_process_group = false;
    OFCmdString pidfile;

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

    srand(static_cast<unsigned int>(time(0)));

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);


    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
        OFLog::addOptions(cmd);
        cmd.addOption("--daemon", "-b", "become daemon");
        cmd.addOption("--pidfile", "-p", 1, "", "store process id in FILE");

        cmd.addOption("--ipcport", 1, "", "tcp/ip port number to listen on");
#ifndef _MSC_VER
        cmd.addOption("--ipcpath", 1, "", "filename to bind unix socket to");
#endif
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

        if (cmd.findOption("--daemon"))
        {
            opt_daemon = true;
        }
        if (cmd.findOption("--pidfile"))
        {
            if (cmd.getValue(pidfile) != OFCommandLine::VS_Normal)
            {
                pidfile = "";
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

        OFLog::configureFromCommandLine(cmd, app);
    }

#ifndef _MSC_VER
    umask(7);
    if (opt_daemon)
    {
        become_daemon(Fork, no_process_group);
    }
#endif

    OFLOG_WARN(somiLogger, "Initializing IPC manager");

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
    ::signal(SIGINT, term_signal_handler);
#endif

    InitService();

    RunService();

    FreeService();

    OFLOG_WARN(somiLogger, "IPC manager stoped");

#ifdef HAVE_WINSOCK_H
    WSACleanup();
#endif
}
