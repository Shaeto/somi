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
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/dsi.h>
#include <somi/intldsi.h>
#include <somi/utils/list.h>
#include <time.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdio.h>
#include <stdlib.h>
#include <somi/logger/library.h>
#include <list>
#include <string>
#include <string_view>

#ifndef _MSC_VER
#include <inttypes.h>
#endif

#define DUMPDSI_VERSION "1.0"
#define DUMPDSI_RELEASEDATE "2008"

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

static std::string normalizeStr(std::string_view str)
{
    std::string res;

    if (str.empty())
        return res;

    for (auto it = str.begin(); it != str.end();)
    {
        if (*it == '\r')
        {
            res += "\\n";
            it++;
            if (*it != '\n')
                continue;
        }
        else if (*it == '\n')
        {
            res += "\\n";
        }
        else
        {
            res += *it;
        }
        it++;
    }

    return res;
}

void dumpdsi(const somi::dsi::node* dsi, bool showTags, bool showAUX, int level)
{
    std::string str;

    // dump tags
    if (showTags)
        for (unsigned int i = 0; i < dsi->get_num_tags(); i++)
        {
            const somi::dsi::tag_item* item = dsi->get_tag(i);

            if (!item)
            {
                printf("unable to get %u tag subitem\n", i);
                continue;
            }
            if (level)
            {
                for (int l = 0; l < level; l++)
                    printf(" ");
            }
            if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
            {
                printf("(%04x,%04x) {\n", item->name >> 16, item->name & 0xffff);
                dumpdsi(item->subitem, showTags, showAUX, level + 1);
                printf("}\n");
            }
            else
            {
                if (item->flags & DSI_FLAG_STRING)
                {
                    dsi->getString(item, str);
                    str = normalizeStr(str);

                    printf("(%04x,%04x) [%s]\n", item->name >> 16, item->name & 0xffff, str.c_str());
                }
                else if (item->flags & DSI_FLAG_INTEGER)
                {
                    printf("(%04x,%04x) [%d]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_integer(item));
                }
                else if (item->flags & DSI_FLAG_INT64)
                {
                    char bufI64[256];
#ifdef _MSC_VER
                    _i64toa(dsi->getInt64(item), bufI64, 10);
#else
                    sprintf(bufI64, "%" PRIu64, dsi->getInt64(item));
#endif
                    printf("(%04x,%04x) [%s]\n", item->name >> 16, item->name & 0xffff, bufI64);
                }
                else if (item->flags & DSI_FLAG_DOUBLE)
                {
                    printf("(%04x,%04x) [%f]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_double(item));
                }
                else if (item->flags & DSI_FLAG_BINARY)
                {
                    printf("(%04x,%04x) [BIN len %u]\n", item->name >> 16, item->name & 0xffff, item->len);
                }
                else if (item->flags & DSI_FLAG_SUBITEM)
                {
                    printf("BROKEN SUBITEM TAG [%u]\n", item->name);
                }
            }
        }
    // dump strs
    if (showAUX)
        for (unsigned int i = 0; i < dsi->get_num_strs(); i++)
        {
            const somi::dsi::str_item* item = dsi->get_str(i);

            if (!item)
            {
                printf("unable to get %u str subitem\n", i);
                continue;
            }
            if (level)
            {
                for (int l = 0; l < level; l++)
                    printf(" ");
            }
            if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
            {
                auto sn = dsi->get_str_name(item);
                printf("(%.*s) {\n", static_cast<int>(sn.length()), sn.data());
                dumpdsi(item->subitem, showTags, showAUX, level + 1);
                if (level)
                {
                    for (int l = 0; l < level; l++)
                        printf(" ");
                }
                printf("}\n");
            }
            else
            {
                if (item->flags & DSI_FLAG_STRING)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("(%.*s) [%s]\n", static_cast<int>(sn.length()), sn.data(), normalizeStr(dsi->get_str_string(item)).c_str());
                }
                else if (item->flags & DSI_FLAG_INTEGER)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("(%.*s) [%d]\n", static_cast<int>(sn.length()), sn.data(), dsi->get_str_integer(item));
                }
                else if (item->flags & DSI_FLAG_INT64)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("(%.*s) ", static_cast<int>(sn.length()), sn.data());
                    char bufI64[256];
#ifdef _MSC_VER
                    _i64toa(dsi->getInt64(item), bufI64, 10);
#else
                    sprintf(bufI64, "%" PRIu64, dsi->getInt64(item));
#endif
                    printf("[%s]\n", bufI64);
                }
                else if (item->flags & DSI_FLAG_DOUBLE)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("(%.*s) [%f]\n", static_cast<int>(sn.length()), sn.data(), dsi->get_str_double(item));
                }
                else if (item->flags & DSI_FLAG_BINARY)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("(%.*s) [BIN len %u]\n", static_cast<int>(sn.length()), sn.data(), item->len);
                }
                else if (item->flags & DSI_FLAG_SUBITEM)
                {
                    auto sn = dsi->get_str_name(item);
                    printf("BROKEN SUBITEM str [%.*s]\n", static_cast<int>(sn.length()), sn.data());
                }
            }
        }
}

void dumpdsi_search(const somi::dsi::node* dsi, const somi::list& tags, const somi::list& auxs, bool showTags, bool showAUX, int level)
{
    std::string str;

    // dump tags
    if (showTags)
    {
        std::string_view name, value;
        tags.Start();

        while (tags.Next(name, value))
        {
            unsigned int group, element;
            if (sscanf(name.data(), "%x:%x", &group, &element) == 2)
            {
                const somi::dsi::tag_item* item = dsi->findTag((static_cast<unsigned int>(group) << 16) | element);
                if (!item)
                    continue;
                if (level)
                {
                    for (int l = 0; l < level; l++)
                        printf(" ");
                }
                if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
                {
                    printf("(%04x,%04x) {\n", item->name >> 16, item->name & 0xffff);
                    dumpdsi(item->subitem, showTags, showAUX, level + 1);
                    printf("}\n");
                }
                else
                {
                    dsi->getString(item, str);
                    str = normalizeStr(str);

                    if (item->flags & DSI_FLAG_STRING)
                    {
                        printf("(%04x,%04x) [%s]\n", item->name >> 16, item->name & 0xffff, str.c_str());
                    }
                    else if (item->flags & DSI_FLAG_INTEGER)
                    {
                        printf("(%04x,%04x) [%d]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_integer(item));
                    }
                    else if (item->flags & DSI_FLAG_INT64)
                    {
                        char bufI64[256];
#ifdef _MSC_VER
                        _i64toa(dsi->getInt64(item), bufI64, 10);
#else
                        sprintf(bufI64, "%" PRIu64, dsi->getInt64(item));
#endif
                        printf("(%04x,%04x) [%s]\n", item->name >> 16, item->name & 0xffff, bufI64);
                    }
                    else if (item->flags & DSI_FLAG_DOUBLE)
                    {
                        printf("(%04x,%04x) [%f]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_double(item));
                    }
                    else if (item->flags & DSI_FLAG_BINARY)
                    {
                        printf("(%04x,%04x) [BIN len %u]\n", item->name >> 16, item->name & 0xffff, item->len);
                    }
                    else if (item->flags & DSI_FLAG_SUBITEM)
                    {
                        printf("BROKEN SUBITEM TAG [%u]\n", item->name);
                    }
                }
            }
        }
    }
    // dump strs
    if (showAUX)
    {
        std::string_view name, value;
        auxs.Start();

        while (auxs.Next(name, value))
        {
            const somi::dsi::str_item* item = dsi->findStr(name);
            if (!item)
                continue;

            if (level)
            {
                for (int l = 0; l < level; l++)
                    printf(" ");
            }
            if (item->subitem && ((item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM))
            {
                std::string_view sn = dsi->get_str_name(item);
                printf("(%.*s) {\n", static_cast<int>(sn.size()), sn.data());
                dumpdsi(item->subitem, showTags, showAUX, level + 1);
                printf("}\n");
            }
            else
            {
                std::string_view sn = dsi->get_str_name(item);
                if (item->flags & DSI_FLAG_STRING)
                {
                    std::string_view sv = dsi->get_str_string(item);
                    printf("(%.*s) [%.*s]\n", static_cast<int>(sn.size()), sn.data(), static_cast<int>(sv.size()), sv.data());
                }
                else if (item->flags & DSI_FLAG_INTEGER)
                {
                    printf("(%.*s) [%d]\n", static_cast<int>(sn.size()), sn.data(), dsi->get_str_integer(item));
                }
                else if (item->flags & DSI_FLAG_INT64)
                {
                    printf("(%.*s) ", static_cast<int>(sn.size()), sn.data());
                    char bufI64[256];
#ifdef _MSC_VER
                    _i64toa(dsi->getInt64(item), bufI64, 10);
#else
                    sprintf(bufI64, "%" PRIu64, dsi->getInt64(item));
#endif
                    printf("[%s]\n", bufI64);
                }
                else if (item->flags & DSI_FLAG_DOUBLE)
                {
                    printf("(%.*s) [%f]\n", static_cast<int>(sn.size()), sn.data(), dsi->get_str_double(item));
                }
                else if (item->flags & DSI_FLAG_BINARY)
                {
                    printf("(%.*s) [BIN len %u]\n", static_cast<int>(sn.size()), sn.data(), item->len);
                }
                else if (item->flags & DSI_FLAG_SUBITEM)
                {
                    printf("BROKEN SUBITEM str [%.*s]\n", static_cast<int>(sn.size()), sn.data());
                }
            }
        }
    }
}

int main(int argc, char* argv[])
{
    bool opt_verbose = false;

    bool opt_debug = false;

    bool opt_showTags = true;
    bool opt_showAUX = true;
    bool opt_printDSInfo = true;
    somi::list tags, auxs;

    srand(time(0));

    OFConsoleApplication app(DUMPDSI_CONSOLE_APPLICATION, DUMPDSI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("dsifile-in", "DSI input filename to be dumped", OFCmdParam::PM_MultiMandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_NoWarning);
        cmd.addOption("--version", "print version information and exit", true /* exclusive */);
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
        cmd.addOption("--no-tags", "-nt", "do not dump DICOM tags");
        cmd.addOption("--no-aux", "-na", "do not dump AUX fields");
        cmd.addOption("--dsi-info", "+di", "print DSI delimiter line (default)", OFCommandLine::AF_NoWarning);
        cmd.addOption("--no-dsi-info", "-di", "do not print DSI delimiter line");
    }

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, DUMPDSI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv, OFCommandLine::PF_ExpandWildcards))
    {
        /* check exclusive options first */

        if (cmd.getParamCount() == 0)
        {
            if (cmd.findOption("--version"))
            {
                return 0;
            }
        }

        if (cmd.findOption("--verbose"))
            opt_verbose = true;

        if (cmd.findOption("--debug"))
        {
            opt_debug = true;
        }

        if (cmd.findOption("--no-tags"))
            opt_showTags = false;

        if (cmd.findOption("--no-aux"))
            opt_showAUX = false;

        if (cmd.findOption("--no-dsi-info"))
            opt_printDSInfo = false;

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

            if (tags.GetCount() || auxs.GetCount())
            {
                dumpdsi_search(&dsi, tags, auxs, opt_showTags, opt_showAUX, 0);
            }
            else
                dumpdsi(&dsi, opt_showTags, opt_showAUX, 0);
        }
        else
        {
            errorCount++;
        }
    }

    somi::log::Free();

    return errorCount;
}
