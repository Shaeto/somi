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

// dsi_test.cpp : Defines the entry point for the console application.
//

#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofcond.h>

#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/logger/library.h>
#include <somi/dsi.h>
#include <somi/intldsi.h>
#include <somi/utils/list.h>
#include <somi/utils/random.h>
#include <json/yaml.h>
#include <json/serializer.h>

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <list>
#include <string>
#include <string_view>

#ifndef _MSC_VER
#include <inttypes.h>
#endif

#define DUMPDSI_VERSION "2.0"
#define DUMPDSI_RELEASEDATE "2026"

#define DUMPDSI_CONSOLE_APPLICATION "dumpdsi"
#define DUMPDSI_CONSOLE_DESCRIPTION "DSI dumping tool"

static char rcsid[] = "somi: " DUMPDSI_CONSOLE_APPLICATION " v" DUMPDSI_VERSION " " DUMPDSI_RELEASEDATE " $";

#define SHORTCOL 4
#define LONGCOL 21

/*
** prepareCmdLineArgs
**
** Should do nothing on Unix OS's.
** On other OS's (e.g. MacOS with CW6) allows command line arguments
** to be input from the standard input.
*/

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
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot map stderr to stdout: " << strerror(errno) << OFendl;
        ofConsole.unlockCerr();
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
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot unbuffer stdout: " << strerror(errno) << OFendl;
        ofConsole.unlockCerr();
    }
    if (setvbuf(stderr, NULL, _IONBF, 0) != 0)
    {
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot unbuffer stderr: " << strerror(errno) << OFendl;
        ofConsole.unlockCerr();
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
    bool opt_verbose = false;

    bool opt_debug = false;

    /* output format types */
    enum E_OutputFormatType
    {
        OFT_Json,
        OFT_JsonStyled,
        OFT_Yaml,
    };

    E_OutputFormatType opt_outputFormat = OFT_JsonStyled;

    bool opt_showTags = true;
    bool opt_showAUX = true;
    bool opt_printDSInfo = true;
    somi::list tags, auxs;

    somi::init_legacy_rand();

    OFConsoleApplication app(DUMPDSI_CONSOLE_APPLICATION, DUMPDSI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("dsifile-in", "DSI input filename to be dumped", OFCmdParam::PM_MultiMandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--verbose", "-v", "verbose mode, print processing details");
        cmd.addOption("--debug", "-d", "debug mode, print debug information");
    }
    cmd.addGroup("search options:");
    {
        cmd.addOption(
            "--tag", "-t", 1, "group:element", "add DICOM TAG field to list of requested fields", OFCommandLine::AF_NoWarning);
        cmd.addOption("--aux", "-a", 1, "name", "add AUX field to list of requested fields", OFCommandLine::AF_NoWarning);
    }
    cmd.addGroup("output options:");
    {
        cmd.addSubGroup("general:");
        cmd.addOption("--no-tags", "-nt", "do not dump DICOM tags");
        cmd.addOption("--no-aux", "-na", "do not dump AUX fields");
        cmd.addOption("--dsi-info", "+di", "print DSI delimiter line (default)", OFCommandLine::AF_NoWarning);
        cmd.addOption("--no-dsi-info", "-di", "do not print DSI delimiter line");
        cmd.addSubGroup("format:");
        cmd.addOption("--json", "-j", "output as JSON (default)");
        cmd.addOption("--json-compact", "-jc", "output as compact JSON");
        cmd.addOption("--yaml", "-y", "output as YAML");
    }

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, DUMPDSI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv, OFCommandLine::PF_ExpandWildcards))
    {
        /* check exclusive options first */
        /* check exclusive options first */
        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                app.printHeader(true);
                return 0;
            }
        }

        if (cmd.findOption("--verbose"))
            opt_verbose = true;

        if (cmd.findOption("--debug"))
        {
            opt_debug = true;
        }

        cmd.beginOptionBlock();
        if (cmd.findOption("--json"))
            opt_outputFormat = OFT_JsonStyled;

        if (cmd.findOption("--json-compact"))
            opt_outputFormat = OFT_Json;

        if (cmd.findOption("--yaml"))
            opt_outputFormat = OFT_Yaml;
        cmd.endOptionBlock();

        cmd.beginOptionBlock();
        if (cmd.findOption("--no-tags"))
            opt_showTags = false;

        if (cmd.findOption("--no-aux"))
            opt_showAUX = false;

        if (cmd.findOption("--no-dsi-info"))
            opt_printDSInfo = false;
        cmd.endOptionBlock();

        std::string option_string;

        cmd.gotoFirstOption();
        // iterate over commandline arguments from first to last
        do
        {
            if (cmd.getCurrentOption(option_string))
            {
                std::string option_value;

                if (option_string == "--tag")
                {
                    cmd.getValue(option_value);
                    if (option_value.length())
                        tags.Add(option_value, "");
                }
                else if (option_string == "--aux")
                {
                    cmd.getValue(option_value);
                    if (option_value.length())
                        auxs.Add(option_value, "");
                }
            }
        } while (cmd.gotoNextOption());
    }

    int errorCount = 0;

    /* create list of input files */
    const char* paramString = NULL;
    const int paramCount = cmd.getParamCount();
    std::list<std::string> inputFiles;
    /* iterate over all input filenames */
    for (int i = 1; i <= paramCount; i++)
    {
        cmd.getParam(i, paramString);

        inputFiles.push_back(paramString);
    }
    /* check whether there are any input files at all */
    if (inputFiles.empty())
        app.printError("no input files to be dumped");

    enum_somiLogLevel logLevel = DELL_warning;
    somi::log::Init("", getLogsPath(), SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF, "", false);
    if (opt_debug)
    {
        logLevel = DELL_debug;
    }
    else if (opt_verbose)
    {
        logLevel = DELL_informational;
    }
    somi::log::getFactory()->setFilter(logLevel);

    // const size_t count = inputFiles.size();

    auto if_iter = inputFiles.begin();
    auto if_last = inputFiles.end();
    /* iterate over all input filenames */
    while (if_iter != if_last)
    {
        const char* current = (*if_iter++).c_str();
        if (opt_printDSInfo)
        {
            printf("DSI: %s\n", current);
        }
        somi::intl::dsi::node dsi;

        if (dsi.read(current).good())
        {
            dsi.initCS();

#if 0
            if (tags.GetCount() || auxs.GetCount())
            {
                dumpdsi_search(&dsi, tags, auxs, opt_showTags, opt_showAUX, 0);
            }
            else
                dumpdsi(&dsi, opt_showTags, opt_showAUX, 0);
#endif
            // временное решение через реконвертацию из JSON
            switch (opt_outputFormat)
            {
                case OFT_JsonStyled:
                    Json::to_stream(std::cout, Json::from_string(dsi.toJSON(opt_showTags, opt_showAUX, "file://")), "\t")
                        << std::endl;
                    break;
                case OFT_Yaml:
                    Json::yaml::to_stream(std::cout, Json::from_string(dsi.toJSON(opt_showTags, opt_showAUX, "file://")));
                    break;
                default:
                    std::cout << dsi.toJSON(opt_showTags, opt_showAUX, "file://") << std::endl;
                    break;
            }
        }
        else
        {
            errorCount++;
        }
    }

    somi::log::Free();

    return errorCount;
}
