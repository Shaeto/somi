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
#include <fcntl.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/oftypes.h>
#include <errno.h>
#include <time.h>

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
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/oflog/oflog.h>
#include <somi/global_path.h>
#include <somi/utils/strutil.h>
#include <somi/ipc.h>
#include <somi/ipcclient.h>
#include <somi/ipcevent.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/urlstring.h>
#include <somi/utils/random.h>
#include <list>
#include <ostream>
#include <string>

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2010"

#define SOMI_CONSOLE_APPLICATION "dcmipc"
#define SOMI_CONSOLE_DESCRIPTION "IPC Client"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);
;

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
// static bool           opt_debug = false;
static bool opt_create_folder = false;
static unsigned int opt_event_timeout = 0;
static std::string opt_event_sender = "anonymous";
static std::string opt_event_recipient = "*";
static std::string opt_event_name;
static std::string opt_event_uid;
static std::string opt_hl7_data;
static std::string opt_json_data;
static std::string opt_dicom_data;
static std::string opt_xml_data;
static std::string opt_event_flags;
static std::string opt_event_inreplyto;
static std::string opt_tcp_host;
static bool opt_cmd_present = false;
static bool opt_wait_answer = false;
static OFCmdSignedInt opt_ipcport = -1;
#ifndef _MSC_VER
static OFCmdString opt_ipcpath = IPCADDRESS;
#endif

static std::list<std::string> opt_event_data;
static std::list<std::string> opt_event_params;

OFLogger somiGetLogger()
{
    return somiLogger;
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

static void prepareCmdLineArgs(int& /* argc */, char** /* argv */, const char* /* progname */)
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
    cout = cerr;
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

int main(int argc, char* argv[])
{
    int app_result = 0;

    somi::init_legacy_rand();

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

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("event-data", "string or file name", OFCmdParam::PM_MultiMandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);

        OFLog::addOptions(cmd);
    }

    cmd.addGroup("ipc client options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--sender", "+s", 1, "[s]ender name: string (default: 'anonymous')", "set sender name");
        cmd.addOption("--recipient", "+r", 1, "[r]ecipient name: string ('*' by default)", "set event recipient");
        cmd.addOption("--timeout", "+t", 1, "[s]econds integer (default: 0)", "set event lifetime (unlimited by default)");
        cmd.addOption("--tcphost", "+host", 1, "[h]ostname by tcp", "connect to remote [h]ostname by tcp, port 34443");
        cmd.addOption("--uid",
            "+u",
            1,
            "[u]nique identifier: string (default: '')",
            "set event unique identifier (autogenerate it by default)");
        cmd.addOption("--flags", "+f", 1, "[f]lags: string (default: '')", "set event flags");
        cmd.addOption("--event-param", "+ep", 1, "[e]vent parameter: string \"name=value\"", "set event parameter");
        cmd.addOption("--json-data", "+json", 1, "[f]ile: string", "create event folder and attach JSON data");
        cmd.addOption("--hl7-data", "+hl7", 1, "[f]ile: string", "create event folder and attach hl7 data");
        cmd.addOption("--dicom-data", "+dcm", 1, "[f]ile: string", "create event folder and attach dicom data");
        cmd.addOption("--xml-data", "+xml", 1, "[f]ile: string", "create event folder and attach xml data");
        cmd.addOption("--in-reply-to", "+in", 1, "[u]nique identifier: string (default: '')", "set in-reply-to uid");
        cmd.addOption(
            "--new-event", "+e", 1, "[e]vent name: string", "send new [e]vent and attach event data from command line");
        cmd.addOption("--new-event-file", "+ef", 1, "[e]vent name: string", "send new [e]vent and attach event data from file");
        cmd.addOption("--wait-answer", "+wa", "wait for answer from recipient");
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


        OFLog::configureFromCommandLine(cmd, app);


        if (cmd.findOption("--timeout"))
        {
            OFCmdUnsignedInt opt_timeout = 0;
            app.checkValue(cmd.getValueAndCheckMinMax(opt_timeout, 0, 86400));
            opt_event_timeout = static_cast<unsigned int>(opt_timeout);
        }

        if (cmd.findOption("--wait-answer"))
            opt_wait_answer = true;

        if (cmd.findOption("--tcphost"))
        {
            app.checkValue(cmd.getValue(opt_tcp_host));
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

        if (cmd.findOption("--sender"))
        {
            app.checkValue(cmd.getValue(opt_event_sender));
            opt_event_sender = somi::url::Decode(opt_event_sender);
        }

        if (cmd.findOption("--recipient"))
        {
            app.checkValue(cmd.getValue(opt_event_recipient));
            opt_event_recipient = somi::url::Decode(opt_event_recipient);
        }

        if (cmd.findOption("--uid"))
        {
            app.checkValue(cmd.getValue(opt_event_uid));
            opt_event_uid = somi::url::Decode(opt_event_uid);
        }

        if (cmd.findOption("--flags"))
        {
            app.checkValue(cmd.getValue(opt_event_flags));
        }

        if (cmd.findOption("--event-param", 0, OFCommandLine::FOM_FirstFromLeft))
        {
            const char* evParam = NULL;
            do
            {
                app.checkValue(cmd.getValue(evParam));
                opt_event_params.push_back(evParam);
            } while (cmd.findOption("--event-param", 0, OFCommandLine::FOM_NextFromLeft));
        }

        if (cmd.findOption("--in-reply-to"))
        {
            app.checkValue(cmd.getValue(opt_event_inreplyto));
            opt_event_inreplyto = somi::url::Decode(opt_event_inreplyto);
        }

        if (cmd.findOption("--json-data"))
        {
            app.checkValue(cmd.getValue(opt_json_data));
            opt_create_folder = true;
        }

        if (cmd.findOption("--hl7-data"))
        {
            app.checkValue(cmd.getValue(opt_hl7_data));
            opt_create_folder = true;
        }

        if (cmd.findOption("--dicom-data"))
        {
            app.checkValue(cmd.getValue(opt_dicom_data));
            opt_create_folder = true;
        }

        if (cmd.findOption("--xml-data"))
        {
            app.checkValue(cmd.getValue(opt_xml_data));
            opt_create_folder = true;
        }

        cmd.beginOptionBlock();
        if (cmd.findOption("--new-event"))
        {
            app.checkValue(cmd.getValue(opt_event_name));

            const int paramCount = cmd.getParamCount();
            for (int i = 1; i <= paramCount; i++)
            {
                const char* paramString = NULL;

                cmd.getParam(i, paramString);

                opt_event_data.push_back(paramString);
            }

            opt_cmd_present = true;
        }

        if (cmd.findOption("--new-event-file"))
        {
            app.checkConflict("--new-event", "--new-event-file", opt_cmd_present);

            app.checkValue(cmd.getValue(opt_event_name));

            const int paramCount = cmd.getParamCount();
            for (int i = 1; i <= paramCount; i++)
            {
                const char* paramString = NULL;

                cmd.getParam(i, paramString);

                OFFile file;  // NOLINT

                if (file.fopen(paramString, "r"))
                {
                    file.fseek(0, SEEK_END);
                    offile_off_t len = file.ftell();

                    if (len > 0)
                    {
                        size_t blen = static_cast<size_t>(len);
                        char* event_data = reinterpret_cast<char*>(malloc(blen + 1));

                        file.rewind();
                        if (errno == 0 && file.fread(event_data, 1, blen) == blen)
                        {
                            event_data[len] = 0;
                            opt_event_data.push_back(event_data);
                        }
                        else
                        {
                            OFLOG_WARN(somiLogger, "Unable to read event data file '" << paramString << "'");
                            app_result = -1;
                        }
                        free(event_data);
                    }
                    else
                    {
                        OFLOG_WARN(somiLogger, "Failed to get file '" << paramString << "' size");
                    }
                }
                else
                {
                    OFLOG_WARN(somiLogger, "Unable to open event data file '" << paramString << "'");
                    app_result = -1;
                }
            }
            opt_cmd_present = true;
        }
        cmd.endOptionBlock();
    }

    if (opt_event_data.empty())
    {
        OFLOG_FATAL(somiLogger, "no input events to be sent");
        exit(1);
    }

    setBasePath();

    if (opt_cmd_present)
    {
        SomiIPCClient client(opt_event_sender);

        bool connect_res = false;
        if (opt_ipcport > 0)
        {
            connect_res = client.connect(DEIPC_TIMEOUT_CONNECT, opt_tcp_host, static_cast<int>(opt_ipcport));
        }
        else
        {
#ifndef _MSC_VER
            connect_res = client.connect(DEIPC_TIMEOUT_CONNECT, opt_ipcpath);
#endif
        }

        if (connect_res)
        {
            auto ev_iter = opt_event_data.begin();
            auto ev_last = opt_event_data.end();
            OFLOG_INFO(somiLogger, "sending input events ...");
            /* iterate over all input events */
            while (ev_iter != ev_last)
            {
                SomiIPCEvent e(opt_event_name,
                    /*opt_event_uid*/ createGUID(),
                    opt_event_inreplyto,
                    (*ev_iter).c_str(),
                    opt_event_sender,
                    opt_event_recipient,
                    opt_event_timeout,
                    opt_event_flags);

                if (opt_json_data.length())
                    e.addFile(opt_json_data, "message.json", true, false);

                if (opt_hl7_data.length())
                    e.addFile(opt_hl7_data, "message.hl7", true, false);

                if (opt_dicom_data.length())
                    e.addFile(opt_dicom_data, "message.dcm", true, false);

                if (opt_xml_data.length())
                    e.addFile(opt_xml_data, "message.xml", true, false);

                auto p_iter = opt_event_params.begin();
                auto p_last = opt_event_params.end();
                while (p_iter != p_last)
                {
                    std::string pName, pValue;

                    somi::strutil::Tokenizer tokenizer((*p_iter), "=");

                    if (tokenizer.nextToken())
                        pName = tokenizer.getToken();
                    if (tokenizer.nextToken())
                        pValue = tokenizer.getToken();

                    e.addOther(pName, pValue);
                    ++p_iter;
                }

                if (opt_create_folder)
                {
                    if (!e.store(somi::fsutil::addElementToFilePath(getEventsPath(), e.getUid())))
                    {
                        OFLOG_ERROR(somiLogger, "Failed to create event!");
                        app_result = -1;
                    }
                }

                if (!client.new_event(6000, e))
                {
                    OFLOG_ERROR(somiLogger, "Failed to send event!");
                    app_result = -1;
                }

                ++ev_iter;
            }
        }
        else
        {
            OFLOG_ERROR(somiLogger, "Failed to connect to IPC manager");
        }
        if (opt_wait_answer)
        {
            SomiIPCEvent* reply = NULL;

            if (client.get_event(60000, reply))
            {
                if (reply)
                {
                    printf("%s\n", reply->getBody().c_str());

                    delete reply;
                    app_result = 01;
                }
                else
                    app_result = -1;
            }
            else
                app_result = -1;
        }
    }
    else
    {
        app.printUsage();
        app_result = -1;
    }

#ifdef HAVE_WINSOCK_H
    WSACleanup();
#endif

    return app_result;
}
