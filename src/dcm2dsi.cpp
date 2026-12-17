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
#include <somi/utils/fmt.h>
#include <somi/utils/random.h>
#include <time.h>
#include <ctype.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcmetinf.h>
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

int main(int argc, char* argv[])
{
    // bool opt_verbose;
    // bool opt_debug;
    // bool opt_showTags = true;
    // bool opt_showAUX = true;
    bool opt_printDSInfo = false;

    somi::init_legacy_rand();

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
                OFStringView sopName = dcmFindNameOfUID(dcmAllStorageSOPClassUIDs[i]);
                std::string prettySOPName;

                bool needSpace = false;
                for (char c : sopName)
                {
                    if (isupper(c) || isdigit(c))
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
                    prettySOPName += c;
                }
                printf("%.*s, %s\n", SOMI_FMT_SV(dcmAllStorageSOPClassUIDs[i]), prettySOPName.c_str());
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

        bool update = false;
        somi::dsi::node dsi;

        if (dsi.read(dsiname).good())
        {
            update = true;
        }


        DcmFileFormat dfile;

        OFCondition cond = dfile.loadFile(current, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (!cond.good())
        {
            fprintf(stderr, "\nCan't open dicom file '%s', %s. skip study...\n", current, cond.text());
            errorCount++;
            continue;
        }

        if (update)
        {
            if (opt_printDSInfo)
                printf("\nupdate %s from %s\n", dsiname.c_str(), current);

            DcmDataset* dset = dfile.getDataset();
            DcmMetaInfo* dmeta = dfile.getMetaInfo();

            cond = dsi.updateFromDataset(dset);
            if (dmeta)
                dsi.updateFromDataset(dmeta);
        }
        else
        {
            if (opt_printDSInfo)
                printf("\ncreate %s from %s\n", dsiname.c_str(), current);

            DcmDataset* dset = dfile.getDataset();
            DcmMetaInfo* dmeta = dfile.getMetaInfo();
            cond = dsi.createFromDataset(dset);
            if (dmeta)
                dsi.addFromDataset(dmeta);
        }

        if (cond.good())
        {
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
