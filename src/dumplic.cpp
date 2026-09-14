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

#include <somi/license/licensebin.h>
#include <somi/license/licensejwt.h>
#include <somi/utils/strutil.h>

#include <openssl/opensslv.h>
#include <openssl/conf.h>
#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/engine.h>
#include <openssl/rand.h>

void CRYPTO_thread_setup(void);
void CRYPTO_thread_cleanup(void);

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2020"

#define SOMI_CONSOLE_APPLICATION "dumplic"
#define SOMI_CONSOLE_DESCRIPTION "Novsys License Dumper"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);
;

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;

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

static somi::license::license* getLicense(const std::string& value)
{
    std::string str1, str2;
    int version = 1;

    if (!value.length())
        return NULL;

    bool licStarted = false;
    size_t i = 0;
    while (i < value.length())
    {
        str1 = "";
        while (i < value.length() && value[i] != '\n' && value[i] != '\r')
        {
            str1 += value[i];
            i++;
        }
        while (i < value.length() && (value[i] == '\n' || value[i] == '\r'))
        {
            i++;
        }

        if (!licStarted)
        {
            if (str1.find("BEGIN NOVSYS") != std::string::npos)
            {
                licStarted = true;
            }
        }
        else
        {
            if (str1.find("END NOVSYS") != std::string::npos)
            {
                licStarted = false;
            }
            else
            {
                somi::strutil::trim(str1);
                str2 += str1;
            }
        }
    }

    std::string licLicenseCode = str2.length() ? str2 : str1;

    if (licLicenseCode.find('.') != std::string::npos)
    {
        // JWT
        version = 2;
    }

    somi::license::license* license = NULL;
    try
    {
        if (version == 2)
        {
            license = new somi::license::licensejwt(licLicenseCode);
        }
        else
        {
            license = new somi::license::licensebin(licLicenseCode);
        }
    }
    catch (const std::exception& e)
    {
        // cant parse or decrypt license
        std::cerr << e.what() << std::endl;
    }

    return license;
}

int main(int argc, char* argv[])
{
    int app_result = 0;

    SSL_library_init();
    SSL_load_error_strings();
    OpenSSL_add_all_algorithms();

    CRYPTO_thread_setup();

    time_t ttm;
    ttm = time(0);
    RAND_seed(&ttm, sizeof(ttm));

    srand((unsigned int) time(0));

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);

    cmd.addParam("lua-in", "some additioanl param will be passed to lua", OFCmdParam::PM_MultiOptional);

    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);

        OFLog::addOptions(cmd);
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

        OFLog::configureFromCommandLine(cmd, app);
    }

    std::string license;
    while (std::cin)
    {
        std::string input_line;
        std::getline(std::cin, input_line);
        license.append(input_line);
    }

    somi::license::license* lic = getLicense(license);

    if (lic)
    {
        std::cout << "typeOf: " << lic->typeOf() << std::endl;
        std::cout << "productId: " << lic->productId() << std::endl;
        std::cout << "productName: " << lic->productName(lic->productId()).c_str() << std::endl;
        std::cout << "hardwareId: " << lic->hardwareId().c_str() << std::endl;
        std::time_t t = lic->dateOfIssue(0);
        char buffer[100];
        std::strftime(buffer, sizeof(buffer), "%a %b %e %H:%M:%S %Y", std::localtime(&t));
        std::cout << "dateOfIssue: " << buffer << std::endl;
        t = lic->dateOfExp(0);
        std::strftime(buffer, sizeof(buffer), "%a %b %e %H:%M:%S %Y", std::localtime(&t));
        std::cout << "dateOfExp: " << buffer << std::endl;
        delete lic;
    }
    else
        app_result = -200;

        // Label not used
        // cleanup:

#ifdef WITH_OPENSSL
#if OPENSSL_VERSION_NUMBER < 0x10100000L
    ENGINE_cleanup();
    CONF_modules_unload(1);
    // Releases the resources allocated by SSL_load_error_strings() function call
    EVP_cleanup();

    CRYPTO_cleanup_all_ex_data();
    ERR_free_strings();
#ifdef ERR_remove_thread_state
    ERR_remove_thread_state(NULL);
#else
    ERR_remove_state(0);
#endif
    CRYPTO_thread_cleanup();
#endif
#else
    OPENSSL_cleanup();
#endif

    return app_result;
}
