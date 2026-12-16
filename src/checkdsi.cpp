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
#include <somi/dsi.h>
#include <somi/utils/list.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/random.h>
#include <somi/vendor.h>
#include <time.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stdio.h>
#include <stdlib.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

class SomiLogStorage;
class SomiLogStorageFactory;

using namespace std::literals;

static std::string g_strLogsPath;
static std::string g_strWorkPath;

static SomiLogStorageFactory* g_logFactory = NULL;
SomiLogStorage* g_somiLog = NULL;

SomiLogStorageFactory* getLogStorageFactory()
{
    return g_logFactory;
}

const std::string& getWorkPath()
{
    return g_strWorkPath;
}

const std::string& getLogsPath()
{
    return g_strLogsPath;
}

void init_logScalars()
{
}

#define DUMPDSI_VERSION "1.0"
#define DUMPDSI_RELEASEDATE "2008"

#define DUMPDSI_CONSOLE_APPLICATION "checkdsi"
#define DUMPDSI_CONSOLE_DESCRIPTION "DSI database tool"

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

static void prepareCmdLineArgsTool(int& argc, char* argv[], const char* progname)
{
    const int bufsize = 2024;
    char buf[bufsize];
    char arg[1024];

    size_t progname_len = strlen(progname);
    argv[0] = new char[progname_len + 1];
    strncpy(argv[0], progname, progname_len);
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

static void prepareCmdLineArgsTool(int& /* argc */, char** /* argv */, const char* /* progname */)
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
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot map stderr to stdout: " << strerror(errno) << std::endl;
        ofConsole.unlockCerr();
    }
#ifndef NO_IOS_BASE_ASSIGN
    /* make cout refer to cerr. This does not work with all iostream implementations :-( */
#ifndef _MSC_VER
    std::cout = std::cerr;
#endif
#endif

    /* make stdout the same as stderr */
    *stdout = *stderr;

#ifndef __BORLANDC__ /* setvbuf on stdout/stderr does not work with Borland C++ */
    /* make sure the buffering is removed */
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0)
    {
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot unbuffer stdout: " << strerror(errno) << std::endl;
        ofConsole.unlockCerr();
    }
    if (setvbuf(stderr, NULL, _IONBF, 0) != 0)
    {
        ofConsole.lockCerr() << "INTERNAL ERROR: cannot unbuffer stderr: " << strerror(errno) << std::endl;
        ofConsole.unlockCerr();
    }
#endif               /* __BORLANDC__ */
#endif
#endif
#endif

    /* no need to process the arguments */
}

#endif

class somiStorageDB
{
public:
    somiStorageDB(const std::string& name)
    : m_name(name)
#ifdef _MSC_VER
    , m_path(std::filesystem::path{ "c:" } / VENDOR_SPECIFIC_PATH / "db" / "storages" / name / "studies")
#else
    , m_path(std::filesystem::path{ "/var" } / VENDOR_SPECIFIC_PATH / "storages" / name / "studies")
#endif
    {
    }

    bool open()
    {
        std::vector<std::string> files;

        printf("Loading list of studies...\n");

        // read list of studies
        if (somi::fsutil::readDirectory(m_path.c_str(), files))
        {
            SCR_GAUGE_INIT(0, 0, files.size());

            for (const auto& name : files)
            {
                std::filesystem::path indexPath = m_path / name / "index.dsi";

                if (somi::fsutil::pathExists(indexPath, 1))
                {
                    // study
                    m_studies.Add(name, "", true);
                }
                SCR_GAUGE_UPDATE(0, 1);
            }
        }
        else
        {
            fprintf(stderr, "Unable to scan folder %s", m_path.c_str());
            return false;
        }

        return true;
    }

    bool checkRouting()
    {
        printf("Checking studies routing info...\n");

        std::string_view name, value;
        time_t nowTime = time(0);

        somi::dsi::node pathStat;

        pathStat.create();

        SCR_GAUGE_INIT(0, 0, m_studies.GetCount());

        m_studies.Start();
        while (m_studies.Next(name, value))
        {
            std::filesystem::path dsiPath = m_path / name / "index.dsi";
            somi::dsi::node dsi;

            if (!dsi.read(dsiPath).good())
            {
                fprintf(stderr, "\nFound bogus index DSI %s\n", dsiPath.c_str());
                continue;
            }
            // get list of images
            const somi::dsi::node* image_list = dsi.findSubStr("objects"sv);

            // get list of route paths
            const somi::dsi::node* route_paths = dsi.findSubStr("route_paths"sv);

            // check if study has paths
            if (route_paths && image_list)
            {
                // iterate through list of paths
                for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
                {
                    somi::dsi::str_item* itemPath = route_paths->get_str(i);
                    const somi::dsi::node* ritem = itemToNode(itemPath);

                    // register path in stat collection
                    std::string_view pathUid = route_paths->get_str_name(itemPath);
                    somi::dsi::node* stat = pathStat.findSubStr(pathUid);
                    if (!stat)
                    {
                        // add path to stat
                        stat = pathStat.setMap(pathUid);
                        std::string str;

                        ritem->find("ae", str, "unknown");
                        stat->add("ae", str);

                        ritem->find("host", str, "unknown");
                        stat->add("host", str);

                        stat->add("port", ritem->findi("port"));
                    }
                    // get study date/time
                    time_t studyTime = dsi.findi64("created");

                    // check if path finished
                    if (ritem->findi64("finished") || (nowTime - studyTime) > WEEKs(1))
                    {
                        int succ = 0, fails = 0;
                        // iterate through list of images
                        for (unsigned int j = 0; j < image_list->get_num_strs(); j++)
                        {
                            std::string_view imageUid = image_list->get_str_name(image_list->get_str(j));

                            time_t routeTime = ritem->findi64(imageUid);

                            if (routeTime)
                            {
                                // image was successfuly routed
                                succ++;
                            }
                            else
                            {
                                // image wasn't routed
                                fails++;
                            }
                        }
                        if (fails)
                        {
                            std::string uid;

                            dsi.find(0x0020000d, uid);
                            fprintf(stderr,
                                "\nStudy %s, path: %.*s [%d unrouted images]\n",
                                uid.c_str(),
                                static_cast<int>(pathUid.size()),
                                pathUid.data(),
                                fails);
                            fprintf(stderr,
                                "study date: %s, path finished: %s\n",
                                epoch2localtime_str(studyTime).c_str(),
                                epoch2localtime_str(ritem->findi64("finished")).c_str());
                            // well well well... time to check all images
                        }
                        stat->add("simages", stat->findi("simages") + succ);
                        stat->add("fimages", stat->findi("fimages") + fails);
                        stat->add("studies", stat->findi("studies") + 1);
                    }
                }
            }
            SCR_GAUGE_UPDATE(0, 1);
        }

        printf("\n");
        printf("---- Storage '%s' routing statistics ----\n", m_name.c_str());
        printf("Number of paths: %u\n", pathStat.get_num_strs());

        // iterate through list of paths
        for (unsigned int i = 0; i < pathStat.get_num_strs(); i++)
        {
            somi::dsi::str_item* itemPath = pathStat.get_str(i);
            const somi::dsi::node* ritem = itemToNode(itemPath);
            std::string_view pathUid = pathStat.get_str_name(itemPath);

            std::string ae, host;

            ritem->find("ae", ae);
            ritem->find("host", host);

            printf("%.*s, ae: %s, host: %s, port %d\n",
                static_cast<int>(pathUid.size()),
                pathUid.data(),
                ae.c_str(),
                host.c_str(),
                ritem->findi("port"));
            printf("\tstudies: %d\n", ritem->findi("studies"));
            printf("\timages: routed [%d] failed [%d]\n", ritem->findi("simages"), ritem->findi("fimages"));
            printf("\n");
        }

        return true;
    }

    bool fixStudyUIDs() const
    {
        printf("Fixing study uids for cache <1.1.10 versions ...\n");

        std::string_view name, value;
        // time_t nowTime = time(0);

        somi::dsi::node pathStat;

        pathStat.create();

        SCR_GAUGE_INIT(0, 0, m_studies.GetCount());

        m_studies.Start();
        while (m_studies.Next(name, value))
        {
            std::filesystem::path dsiPath = m_path / name / "index.dsi";
            somi::dsi::node dsi;

            if (!dsi.read(dsiPath).good())
            {
                fprintf(stderr, "\nFound bogus index DSI %s\n", dsiPath.c_str());
                continue;
            }
            // get study date/time
            // time_t studyTime = dsi.findi64("created");
            // get list of images
            const somi::dsi::node* image_list = dsi.findSubStr("objects"sv);

            // get first image to get correct study uid
            if (image_list->get_num_strs())
            {
                DcmFileFormat dfile;

                std::string_view imageUid = image_list->get_str_name(image_list->get_str(0));
                if (imageUid.empty())
                    break;

                std::filesystem::path image_path = m_path / name / (std::string(imageUid) + ".dcm");

                OFCondition cond = dfile.loadFile(image_path.c_str(), EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
                if (!cond.good())
                {
                    fprintf(stderr, "\nCan't open dicom file '%s', %s. skip study...\n", image_path.c_str(), cond.text());
                    continue;
                }

                DcmDataset* dset = dfile.getDataset();

                const char* studyUID = NULL;

                // read study attributes
                if (dset->findAndGetString(DCM_StudyInstanceUID, studyUID).bad() || studyUID == NULL)
                {
                    fprintf(stderr, "\nCan't get study uid from the image. skip study...\n");
                    continue;
                }

                std::string strStudyUID = studyUID;

                somi::strutil::trim(strStudyUID);

                std::string dsiStudyUID;

                if (dsi.find(0x0020000d, dsiStudyUID))
                {
                    somi::strutil::trim(strStudyUID);
                    if (strStudyUID != dsiStudyUID)
                    {
                        dsi.add(0x0020000d, strStudyUID);

                        dsi.write(dsiPath);

                        fprintf(stderr, "\ndsi fixed: %s->%s\n", dsiStudyUID.c_str(), strStudyUID.c_str());
                    }
                }

                if (strStudyUID.length())
                {
                    if (strStudyUID != name)
                    {
                        // trying to fix cache entry
                        std::filesystem::path oldPath = m_path / name;
                        std::filesystem::path newPath = m_path / strStudyUID;
                        if (!somi::fsutil::pathExists(newPath))
                        {
                            if (!rename(oldPath.c_str(), newPath.c_str()))
                            {
                                fprintf(stderr, "\nstudy fixed: %s->%s\n", oldPath.c_str(), newPath.c_str());
                            }
                            else
                            {
                                fprintf(stderr, "\nfailed to rename: %s->%s\n", oldPath.c_str(), newPath.c_str());
                            }
                        }
                    }
                }
            }
            SCR_GAUGE_UPDATE(0, 1);
        }

        return true;
    }

    size_t getNumStudies() const
    {
        return m_studies.GetCount();
    }

    const std::filesystem::path& getPath() const
    {
        return m_path;
    }

protected:
private:
    std::string m_name;
    std::filesystem::path m_path;
    somi::list m_studies;
};


enum toolCommandEnum
{
    tcUnknown = 0,
    tcCheckRouting,
    tcFixStudyUIDS
};

int main(int argc, char* argv[])
{
    // Set but never read
    // bool opt_verbose;
    // bool opt_debug;

    toolCommandEnum command = tcUnknown;

    somi::init_legacy_rand();

    OFConsoleApplication app(DUMPDSI_CONSOLE_APPLICATION, DUMPDSI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("storage-name", "DSI storage to be checked", OFCmdParam::PM_Mandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit");
        cmd.addOption("--version", "print version information and exit", true /* exclusive */);
        cmd.addOption("--verbose", "-v", "verbose mode, print processing details");
        cmd.addOption("--debug", "-d", "debug mode, print debug information");
    }

    cmd.addGroup("database commands:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--check-routing", "-cr", "check study routing records");
        cmd.addOption("--fix-cacheuids", "-fu", "check and fix cache uids");
    }

    /* evaluate command line */
    prepareCmdLineArgsTool(argc, argv, DUMPDSI_CONSOLE_APPLICATION);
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

        // if (cmd.findOption("--verbose"))
        //     opt_verbose = true;
        // if (cmd.findOption("--debug")) {
        //     opt_debug = true;
        // }

        if (cmd.findOption("--check-routing"))
        {
            command = tcCheckRouting;
        }
        else if (cmd.findOption("--fix-cacheuids"))
        {
            command = tcFixStudyUIDS;
        }
    }

    /* first parameter is treated as the input filename */
    OFCmdString storage_name;
    cmd.getParam(1, storage_name);

    somiStorageDB db(storage_name);

    if (!db.open())
    {
        return -1;
    }

    printf("Storage '%s', path '%s'\n", storage_name.c_str(), db.getPath().c_str());
    printf("Loaded %u studies\n", static_cast<unsigned int>(db.getNumStudies()));

    switch (command)
    {
        case tcCheckRouting:
            db.checkRouting();
            break;
        case tcFixStudyUIDS:
            db.fixStudyUIDs();
            break;
        case tcUnknown:
            [[fallthrough]];
        default:;
            // NOP
    }

    return 0;
}
