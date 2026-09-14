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
#include <dcmtk/dcmdata/cmdlnarg.h> /* for prepareCmdLineArgs */
#include <dcmtk/dcmdata/dcuid.h>    /* for dcmtk version name */
#include <somi/dsi.h>
#include <somi/utils/fsutils.h>
#include <time.h>
#include <ctype.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <list>
#include <string>
#include <string_view>

#define DCM2DSI_VERSION "1.0"
#define DCM2DSI_RELEASEDATE "2008"

#define DCM2DSI_CONSOLE_APPLICATION "dcm2dsi"
#define DCM2DSI_CONSOLE_DESCRIPTION "DCM to DSI conversion tool"

static char rcsid[] = "somi: " DCM2DSI_CONSOLE_APPLICATION " v" DCM2DSI_VERSION " " DCM2DSI_RELEASEDATE " $";

#define SHORTCOL 4
#define LONGCOL 21

void dumpdsi(const somi::dsi::node* dsi, bool showTags, bool showAUX, int level)
{
    // dump tags
    if (showTags)
        for (unsigned int i = 0; i < dsi->get_num_tags(); i++)
        {
            const somi::dsi::tag_item* item = dsi->get_tag(i);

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
                    std::string_view sv = dsi->get_tag_string(item, "");
                    printf(
                        "(%04x,%04x) [%.*s]\n", item->name >> 16, item->name & 0xffff, static_cast<int>(sv.size()), sv.data());
                }
                else if (item->flags & DSI_FLAG_INTEGER)
                {
                    printf("(%04x,%04x) [%d]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_integer(item));
                }
                else if (item->flags & DSI_FLAG_DOUBLE)
                {
                    printf("(%04x,%04x) [%f]\n", item->name >> 16, item->name & 0xffff, dsi->get_tag_double(item));
                }
                else if (item->flags & DSI_FLAG_BINARY) {}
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
                    std::string_view sn = dsi->get_str_name(item);
                    std::string_view sv = dsi->get_str_string(item);
                    printf("(%.*s) [%.*s]\n", static_cast<int>(sn.size()), sn.data(), static_cast<int>(sv.size()), sv.data());
                }
                else if (item->flags & DSI_FLAG_INTEGER)
                {
                    std::string_view sn = dsi->get_str_name(item);
                    printf("(%.*s) [%d]\n", static_cast<int>(sn.size()), sn.data(), dsi->get_str_integer(item));
                }
                else if (item->flags & DSI_FLAG_INT64)
                {
                    std::string_view sn = dsi->get_str_name(item);
                    printf("(%.*s) [%" PRIi64 "]\n", static_cast<int>(sn.size()), sn.data(), dsi->getInt64(item));
                }
                else if (item->flags & DSI_FLAG_DOUBLE)
                {
                    std::string_view sn = dsi->get_str_name(item);
                    printf("(%.*s) [%f]\n", static_cast<int>(sn.size()), sn.data(), dsi->get_str_double(item));
                }
                else if (item->flags & DSI_FLAG_BINARY) {}
                else if (item->flags & DSI_FLAG_SUBITEM)
                {
                    std::string_view sn = dsi->get_str_name(item);
                    printf("BROKEN SUBITEM str [%.*s]\n", static_cast<int>(sn.size()), sn.data());
                }
            }
        }
}

int main(int argc, char* argv[])
{
    // bool opt_verbose;
    // bool opt_debug;
    // bool opt_showTags = true;
    // bool opt_showAUX = true;
    bool opt_printDSInfo = false;

    srand(time(0));

    dcmReadImplPrivAttribMaxLengthAsSQ.set(true);
    dcmIgnoreParsingErrors.set(true);
    // fix problem with unexpected encoding from some modalities
    dcmAcceptUnexpectedImplicitEncoding.set(true);
    // fix incorrect delimitation items
    dcmReplaceWrongDelimitationItem.set(true);
    // fix UN private pixel tags conversion
    dcmEnableUnknownPixelDataVRConversion.set(true);
    dcmUseExplLengthPixDataForEncTS.set(true);

    OFConsoleApplication app(DCM2DSI_CONSOLE_APPLICATION, DCM2DSI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("dcmfile-in", "DCM input filename to be converted", OFCmdParam::PM_MultiMandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--verbose", "-v", "verbose mode, print processing details");
        cmd.addOption("--print-sop-classes", "-s", "print all supported sop classes");
        cmd.addOption("--debug", "-d", "debug mode, print debug information");
    }
    cmd.addGroup("output options:");
    {
        cmd.addOption("--dsi-info", "+di", "print DSI delimiter line (default)");
        cmd.addOption("--no-dsi-info", "-di", "do not print DSI delimiter line");
    }

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, DCM2DSI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv, OFCommandLine::PF_ExpandWildcards))
    {
        /* check exclusive options first */

        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                return 0;
            }
        }

        if (cmd.findOption("--verbose"))
        {
            // opt_verbose = true;
            opt_printDSInfo = true;
        }

        if (cmd.findOption("--debug"))
        {
            // opt_debug = true;
        }

        if (cmd.findOption("--dsi-info")) {}

        if (cmd.findOption("--no-dsi-info")) {}

        if (cmd.findOption("--print-sop-classes"))
        {
            for (int i = 0; i < numberOfDcmAllStorageSOPClassUIDs; i++)
            {
                const char* sopName = dcmFindNameOfUID(dcmAllStorageSOPClassUIDs[i]);
                std::string prettySOPName;

                bool needSpace = false;
                while (sopName && *sopName)
                {
                    if (isupper(*sopName) || isdigit(*sopName))
                    {
                        if (needSpace)
                        {
                            prettySOPName += ' ';
                            needSpace = false;
                        }
                    }
                    else
                    {
                        needSpace = true;
                    }
                    prettySOPName += *sopName;
                    sopName++;
                }
                printf("%s, %s\n", dcmAllStorageSOPClassUIDs[i], prettySOPName.c_str());
            }
        }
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

    // const size_t count = inputFiles.size();
    const char* current = NULL;
    auto if_iter = inputFiles.begin();
    auto if_last = inputFiles.end();
    /* iterate over all input filenames */
    while (if_iter != if_last)
    {
        current = (*if_iter++).c_str();

        std::string dsiname = somi::fsutil::extractFileName(current, false) + ".dsi";

        if (opt_printDSInfo)
        {
            printf("CONVERT: %s->%s\n", current, dsiname.c_str());
        }

        somi::dsi::node dsi;

        if (!dsi.read(dsiname).good())
            dsi.create();

        DcmFileFormat dfile;

        OFCondition cond = dfile.loadFile(current, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (!cond.good())
        {
            fprintf(stderr, "\nCan't open dicom file '%s', %s. skip study...\n", current, cond.text());
            errorCount++;
            continue;
        }

        DcmDataset* dset = dfile.getDataset();

        if (dset != nullptr && dsi.updateFromDataset(dset).good())
        {
#if 0
// test !
            somi::dsi::node *s1 = dsi.addSubItem("sq1");
            somi::dsi::node *s2 = s1->addSubItem("sq2");
            s2->add("int", 123);
            s2->add("double", 123.321);
            s2->add("char", "test string");
            s2->add64("int64", (int64_t) 1234567890123LL);
#endif
            dsi.write(dsiname, true, true);
        }
        else
        {
            fprintf(stderr, "\nFailed to update dsi from existing dicom dataset\n");
            errorCount++;
        }
    }
    return errorCount;
}
