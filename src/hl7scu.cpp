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

#include <somi/config.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/ofstream.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmtls/tlsopt.h> /* for DcmTLSOptions */
#include <dcmtk/dcmtls/tlscond.h>
#include <somi/error.h>
#include <somi/net/address.h>
#include <somi/net/ssl/layer.h>
#include <somi/net/sock/connector.h>
#include <somi/hl7/ack.h>
#include <somi/hl7/mllp.h>
#include <somi/hl7/error.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdlib.h>
#include <somi/hl7/definition.h>
#include <somi/hl7/message.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <somi/net/tcp/connection.h>
#include <ctime>
#include <functional>
#include <list>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#if defined(HAVE_WINDOWS_H) || defined(HAVE_FNMATCH_H)
#define PATTERN_MATCHING_AVAILABLE
#endif

#define NSSOMI_CONSOLE_APPLICATION "hl7scu"

static OFLogger hl7scuLogger = OFLog::getLogger("somi.apps." NSSOMI_CONSOLE_APPLICATION);

static char rcsid[] = "$somi: " NSSOMI_CONSOLE_APPLICATION " v" NSSOMI_VERSION_STRING " " NSSOMI_RELEASEDATE " $";

static enum class HL7_FileReadMode { autoDetect } opt_readMode = HL7_FileReadMode::autoDetect;

static bool opt_scanDir = false;
static bool opt_recurse = false;
static bool opt_renameFile = false;
static const char* opt_scanPattern = "";

static bool opt_haltOnUnsuccessfulSend = true;

static OFCmdUnsignedInt opt_repeatCount = 1;
static const char* opt_configFile = NULL;
static const char* opt_profileName = NULL;
OFCmdUnsignedInt opt_timeout = 30;
OFCmdUnsignedInt opt_hl7_timeout = 30;
OFCmdUnsignedInt opt_socket_timeout = 60;

/* helper macro for converting stream output to a string */
#define CONVERT_TO_STRING(output, strN) \
    optStream.str("");                  \
    optStream.clear();                  \
    optStream << output;                \
    std::string strN = optStream.str()

#define SHORTCOL 4
#define LONGCOL 19

static OFCondition sendMessage(somi::net::Connection& con, const somi::hl7::net::MLLP& mllp, const std::string& fname);

class DcmHL7SCUTLSOptions : public DcmTLSOptions
{
public:
    DcmHL7SCUTLSOptions() : DcmTLSOptions(NET_REQUESTOR)
    {
    }

    using DcmTLSOptions::createTransportLayer;
    OFCondition createTransportLayer(std::shared_ptr<somi::net::Layer>& layer, OFConsoleApplication& app, OFCommandLine& cmd)
    {
        // use mode that was passed via command line options
        DcmTLSCRLVerification crlmode = opt_crlMode;

        std::unique_ptr<somi::net::LayerSSL> _tLayer
            = std::make_unique<somi::net::LayerSSL>(opt_networkRole, opt_readSeedFile, false);
        if (_tLayer == nullptr)
            return DCMTLS_EC_FailedToCreateTLSTransportLayer;

        if (cmd.findOption("--add-cert-file", 0, OFCommandLine::FOM_First))
        {
            const char* current = NULL;
            do
            {
                app.checkValue(cmd.getValue(current));
                if (_tLayer->addTrustedCertificateFile(current, opt_keyFileFormat).bad())
                {
                    DCMTLS_WARN("unable to load certificate file '" << current << "', ignoring");
                }
            } while (cmd.findOption("--add-cert-file", 0, OFCommandLine::FOM_Next));
        }

        if (cmd.findOption("--add-cert-dir", 0, OFCommandLine::FOM_First))
        {
            const char* current = NULL;
            do
            {
                app.checkValue(cmd.getValue(current));
                if (_tLayer->addTrustedCertificateDir(current, opt_keyFileFormat).bad())
                {
                    DCMTLS_WARN("unable to load certificates from directory '" << current << "', ignoring");
                }
            } while (cmd.findOption("--add-cert-dir", 0, OFCommandLine::FOM_Next));
        }

        if (cmd.findOption("--add-crl-file", 0, OFCommandLine::FOM_First))
        {
            const char* current = NULL;
            do
            {
                app.checkValue(cmd.getValue(current));
                if (_tLayer->addCertificateRevocationList(current, opt_keyFileFormat).good())
                {
                    // enable default CRL verification mode if file was loaded successfully
                    if (crlmode == TCR_noCRL)
                        crlmode = TCR_checkLeafCRL;
                }
                else
                {
                    DCMTLS_WARN("unable to load CRL file '" << current << "', ignoring");
                }
            } while (cmd.findOption("--add-crl-file", 0, OFCommandLine::FOM_Next));
        }

        // set CRL verification mode
        _tLayer->setCRLverification(crlmode);

        OFCondition cond;
        if (opt_doAuthenticate)
        {
            if (opt_passwd)
                _tLayer->setPrivateKeyPasswd(opt_passwd);
            else
                _tLayer->setPrivateKeyPasswdFromConsole();

            cond = _tLayer->setPrivateKeyFile(opt_privateKeyFile, opt_keyFileFormat);

            // replace the low-level error message with an easier to understand one
            if (cond.bad())
                return DCMTLS_EC_FailedToLoadPrivateKey(opt_privateKeyFile);

            cond = _tLayer->setCertificateFile(opt_certificateFile, opt_keyFileFormat, opt_tlsProfile);

            // replace the low-level error message with an easier to understand one
            if (cond.bad())
                return DCMTLS_EC_FailedToLoadCertificate(opt_certificateFile);

            if (!_tLayer->checkPrivateKeyMatchesCertificate())
                return DCMTLS_EC_MismatchedPrivateKeyAndCertificate(opt_privateKeyFile, opt_certificateFile);
        }

        // set TLS profile
        cond = _tLayer->setTLSProfile(opt_tlsProfile);
        if (cond.bad())
            return cond;

        // add additional ciphersuites
        if (cmd.findOption("--cipher", 0, OFCommandLine::FOM_First))
        {
            const char* current = NULL;
            do
            {
                app.checkValue(cmd.getValue(current));
                cond = _tLayer->addCipherSuite(current);
                if (cond.bad())
                    return cond;
            } while (cmd.findOption("--cipher", 0, OFCommandLine::FOM_Next));
        }

        cond = _tLayer->activateCipherSuites();
        if (cond.bad())
            return cond;

        // set SNI names
        _tLayer->setClientSNI(opt_clientSNI);
        _tLayer->setServerSNI(opt_serverSNI);

        // loading of DH parameters should happen after the call to setTLSProfile()
        // because otherwise we cannot check profile specific restrictions
        if (opt_dhparam && !(_tLayer->setTempDHParameters(opt_dhparam)))
            DCMTLS_WARN("unable to load temporary DH parameter file '" << opt_dhparam << "', ignoring");

        _tLayer->setCertificateVerification(opt_certVerification);

        layer = std::move(_tLayer);

        return EC_Normal;
    }
};

int main(int argc, char* argv[])
{
    std::stringstream optStream;

    std::list<std::string> fileNameList;  // list of files to transfer

    const char* opt_calledUrl = NULL;
    const char* opt_callingUrl = NULL;

    DcmHL7SCUTLSOptions tlsOptions;

    OFStandard::initializeNetwork();
#ifdef WITH_OPENSSL
    DcmTLSTransportLayer::initializeOpenSSL();
#endif

    std::string temp_str;
    OFConsoleApplication app(NSSOMI_CONSOLE_APPLICATION, "Simple HL7 message sender", rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("url", "URL address of HL7 peer");
    cmd.addParam("hl7file-in", "HL7 file or directory to be transmitted", OFCmdParam::PM_MultiMandatory);

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
    cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
    OFLog::addOptions(cmd);

    cmd.addGroup("input options:");
    cmd.addSubGroup("input file format:");
    cmd.addOption("--read-hl7", "+f", "read plain HL7 message or MLLP stream (default)");
    cmd.addSubGroup("input files:");
    cmd.addOption("--scan-directories", "+sd", "scan directories for input files (dcmfile-in)");
#ifdef PATTERN_MATCHING_AVAILABLE
    cmd.addOption("--scan-pattern",
        "+sp",
        1,
        "[p]attern: string (only with --scan-directories)",
        "pattern for filename matching (wildcards)");
#endif
    cmd.addOption("--no-recurse", "-r", "do not recurse within directories (default)");
    cmd.addOption("--recurse", "+r", "recurse within specified directories");
    cmd.addOption("--no-rename", "-rn", "do not rename processed files (default)");
    cmd.addOption("--rename", "+rn", "append .done/.bad to processed files");
    cmd.addGroup("network options:");
    cmd.addSubGroup("application address:");
    cmd.addOption("--calling", "-ca", 1, "[a]ddress: string", "set my calling address");
    cmd.addSubGroup("protocol profile from configuration file:");
    cmd.addOption("--config-file", "-cf", 2, "[f]ilename, [p]rofile: string", "use profile p from config file f");
    cmd.addSubGroup("other network options:");
    cmd.addOption("--timeout", "-to", 1, "[s]econds: integer (default: unlimited)", "timeout for connection requests");
    CONVERT_TO_STRING("[s]econds: integer (default: " << opt_socket_timeout << ")", optString1);
    cmd.addOption("--socket-timeout", "-ts", 1, optString1.c_str(), "timeout for network socket (0 for none)");
    CONVERT_TO_STRING("[s]econds: integer (default: " << opt_hl7_timeout << ")", optString2);
    cmd.addOption("--hl7-timeout", "-t7", 1, optString2.c_str(), "timeout for HL7 messages");
    cmd.addOption("--repeat", 1, "[n]umber: integer", "repeat n times");
    cmd.addOption("--no-halt", "-nh", "do not halt if unsuccessful store encountered\n(default: do halt)");

    // add TLS specific command line options if (and only if) we are compiling with OpenSSL
    tlsOptions.addTLSCommandlineOptions(cmd);

    /* evaluate command line */
    // prepareCmdLineArgs(argc, argv, NSSOMI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv))
    {
        /* check exclusive options first */
        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                app.printHeader(true /*print host identifier*/);
                COUT << OFendl << "External libraries used:";
                COUT << " none" << OFendl;

                // print OpenSSL version if (and only if) we are compiling with OpenSSL
                tlsOptions.printLibraryVersion();
                return 0;
            }

            // check if the command line contains the --list-ciphers option
            if (tlsOptions.listOfCiphersRequested(cmd))
            {
                tlsOptions.printSupportedCiphersuites(app, COUT);
                return 0;
            }

            // check if the command line contains the --list-profiles option
            if (tlsOptions.listOfProfilesRequested(cmd))
            {
                tlsOptions.printSupportedTLSProfiles(app, COUT);
                return 0;
            }
        }

        /* command line parameters */

        cmd.getParam(1, opt_calledUrl);

        OFLog::configureFromCommandLine(cmd, app);

        if (cmd.findOption("--calling"))
        {
            app.checkValue(cmd.getValue(opt_callingUrl));
        }

        cmd.beginOptionBlock();
        if (cmd.findOption("--read-hl7"))
            opt_readMode = HL7_FileReadMode::autoDetect;
        cmd.endOptionBlock();

        if (cmd.findOption("--scan-directories"))
            opt_scanDir = true;
#ifdef PATTERN_MATCHING_AVAILABLE
        if (cmd.findOption("--scan-pattern"))
        {
            app.checkDependence("--scan-pattern", "--scan-directories", opt_scanDir);
            app.checkValue(cmd.getValue(opt_scanPattern));
        }
#endif
        cmd.beginOptionBlock();
        if (cmd.findOption("--no-recurse"))
            opt_recurse = false;
        if (cmd.findOption("--recurse"))
        {
            app.checkDependence("--recurse", "--scan-directories", opt_scanDir);
            opt_recurse = true;
        }
        cmd.endOptionBlock();

        cmd.beginOptionBlock();
        if (cmd.findOption("--no-rename"))
            opt_renameFile = false;
        if (cmd.findOption("--rename"))
            opt_renameFile = true;
        cmd.endOptionBlock();

        if (cmd.findOption("--config-file"))
        {
            // check conflicts with other command line options
            // app.checkConflict("--config-file", "--combine", opt_combineProposedTransferSyntaxes);

            app.checkValue(cmd.getValue(opt_configFile));
            app.checkValue(cmd.getValue(opt_profileName));

            // read configuration file. The profile name is checked later.
            // ...
        }

        if (cmd.findOption("--timeout"))
        {
            app.checkValue(cmd.getValueAndCheckMinMax(opt_timeout, 0, 86400));
            dcmConnectionTimeout.set(OFstatic_cast(Sint32, opt_timeout));
        }

        if (cmd.findOption("--socket-timeout"))
            app.checkValue(cmd.getValueAndCheckMinMax(opt_socket_timeout, 0, 86400));

        // always set the timeout values since the global default might be different
        dcmSocketSendTimeout.set(OFstatic_cast(Sint32, opt_socket_timeout));
        dcmSocketReceiveTimeout.set(OFstatic_cast(Sint32, opt_socket_timeout));

        if (cmd.findOption("--hl7-timeout"))
        {
            app.checkValue(cmd.getValueAndCheckMinMax(opt_hl7_timeout, 0, 86400));
        }

        if (cmd.findOption("--repeat"))
            app.checkValue(cmd.getValueAndCheckMin(opt_repeatCount, 1));
        if (cmd.findOption("--no-halt"))
            opt_haltOnUnsuccessfulSend = false;

        // evaluate (most of) the TLS command line options (if we are compiling with OpenSSL)
        tlsOptions.parseArguments(app, cmd);
    }

    /* print resource identifier */
    OFLOG_DEBUG(hl7scuLogger, rcsid << OFendl);

    /* finally, create list of input files */
    const char* paramString = NULL;
    const int paramCount = cmd.getParamCount();
    std::list<std::string> inputFiles;
    if (opt_scanDir)
        OFLOG_INFO(hl7scuLogger, "determining input files ...");
    /* iterate over all input filenames/directories */
    for (int i = 2; i <= paramCount; i++)
    {
        cmd.getParam(i, paramString);
        /* search directory recursively (if required) */
        if (OFStandard::dirExists(paramString))
        {
            if (opt_scanDir)
                OFStandard::searchDirectoryRecursively(paramString, inputFiles, opt_scanPattern, "" /*dirPrefix*/, opt_recurse);
            else
                OFLOG_WARN(hl7scuLogger, "ignoring directory because option --scan-directories is not set: " << paramString);
        }
        else
            inputFiles.push_back(paramString);
    }
    /* check whether there are any input files at all */
    if (inputFiles.empty())
    {
        OFLOG_FATAL(hl7scuLogger, "no input files to be sent");
        exit(1);
    }

    /* check input files */
    std::string errormsg;
    auto if_iter = inputFiles.begin();
    auto if_last = inputFiles.end();
    OFLOG_INFO(hl7scuLogger, "checking input files ...");
    /* iterate over all input filenames */
    while (if_iter != if_last)
    {
        const char* currentFilename = (*if_iter).c_str();
        if (OFStandard::fileExists(currentFilename))
        {
            fileNameList.push_back(currentFilename);
        }
        else
        {
            errormsg = "cannot access file: ";
            errormsg += currentFilename;
            if (opt_haltOnUnsuccessfulSend)
            {
                OFLOG_FATAL(hl7scuLogger, errormsg);
                exit(1);
            }
            else
                OFLOG_WARN(hl7scuLogger, errormsg << ", ignoring file");
        }
        ++if_iter;
    }

    /* initialize network, i.e. create an instance of T_ASC_Network*. */
    OFCondition cond;

    somi::net::Address callingAddress;
    somi::net::Address calledAddress;
    if (opt_calledUrl)
    {
        calledAddress = somi::net::Address(opt_calledUrl);
    }

    if (calledAddress.defined())
    {
        switch (calledAddress.scheme().typeof())
        {
            case somi::net::Scheme::Type::dicom:
            case somi::net::Scheme::Type::dicoms:
            case somi::net::Scheme::Type::hl7:
            case somi::net::Scheme::Type::hl7s:
                break;
            default:
                errormsg = "wrong URL address of HL7 peer: " + calledAddress.toString();
                OFLOG_FATAL(hl7scuLogger, errormsg);
                exit(1);
        }
    }
    else
    {
        errormsg = "invalid URL address of HL7 peer: " + calledAddress.toString();
        OFLOG_FATAL(hl7scuLogger, errormsg);
        exit(1);
    }

    std::unique_ptr<somi::net::Connection> conn;
    std::shared_ptr<somi::net::Layer> layer;
    bool secureConnection = calledAddress.isSecure();

    if (secureConnection)
    {
        cond = tlsOptions.createTransportLayer(layer, app, cmd);
        if (cond.bad())
        {
            errormsg
                = "Failed to create secure transport layer for HL7 peer: " + calledAddress.toString() + "(" + cond.text() + ")";
            OFLOG_FATAL(hl7scuLogger, errormsg);
            return 1;
        }
    }
    else
    {
        layer = std::make_shared<somi::net::Layer>();
        if (layer == nullptr)
        {
            errormsg = "Failed to create unsecure transport layer for HL7 peer: " + calledAddress.toString();
            OFLOG_FATAL(hl7scuLogger, errormsg);
            return 1;
        }
    }

    somi::net::SocketTCPLazyConnector connector(static_cast<unsigned int>(opt_timeout),
        static_cast<unsigned int>(opt_socket_timeout),
        [secureConnection, &layer]([[maybe_unused]] const somi::net::Address& calling,
            [[maybe_unused]] const somi::net::Address& called,
            DcmNativeSocketType sock,
            int transferTimeout,
            std::unique_ptr<somi::net::Connection>& con) -> OFCondition
        {
            std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, secureConnection));
            if (tcon == nullptr)
                return EC_IllegalParameter;
            con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout, layer, std::move(tcon));
            if (con == nullptr)
                return EC_MemoryExhausted;
            return EC_Normal;
        });


    /* try to establish a network connection to another HL7 application. */
    OFLOG_INFO(hl7scuLogger, "Requesting Connection");
    cond = connector.connect(callingAddress, calledAddress, nullptr, conn);
    if (cond.bad())
    {
        errormsg = "Failed to connect to HL7 peer: " + calledAddress.toString() + ", " + cond.text();
        OFLOG_FATAL(hl7scuLogger, errormsg);
        exit(1);
    }

    /* dump general information concerning the establishment of the network connection if required */
    OFLOG_INFO(hl7scuLogger, "Connection Accepted");

    somi::hl7::net::MLLP mllp;

    /* do the real work, i.e. for all files which were specified in the */
    /* command line, transmit the HL7 messages to the application. */
    cond = EC_Normal;
    bool unsuccessfulSendEncountered = false;
    auto iter = fileNameList.begin();
    auto enditer = fileNameList.end();

    while ((iter != enditer) && cond.good())
    {
        cond = sendMessage(*conn, mllp, *iter);
        if (cond.bad())
        {
            unsuccessfulSendEncountered = true;
        }
        ++iter;
    }

    if (cond.bad())
        OFLOG_ERROR(hl7scuLogger, "HL7 Request Failed: " << DimseCondition::dump(temp_str, cond));

    /* release connection */
    OFLOG_INFO(hl7scuLogger, "Releasing Connection");
    ///

    OFStandard::shutdownNetwork();

    cond = tlsOptions.writeRandomSeed();
    if (cond.bad())
    {
        // failure to write back the random seed is a warning, not an error
        OFLOG_WARN(hl7scuLogger, DimseCondition::dump(temp_str, cond));
    }

    int exitCode = 0;
    if (opt_haltOnUnsuccessfulSend && unsuccessfulSendEncountered)
    {
        exitCode = 1;
    }

    return exitCode;
}

static void renameFile(const std::string& fname, const char* fext)
{
    if (!opt_renameFile)
        return;
    std::string fnewname(fname);
    fnewname += fext;
    if (OFStandard::renameFile(fname, fnewname))
        OFLOG_DEBUG(hl7scuLogger, "renamed file '" << fname << "' to '" << fnewname << "'");
    else
        OFLOG_WARN(hl7scuLogger, "cannot rename file '" << fname << "' to '" << fnewname << "'");
}

static OFCondition recvACK(somi::net::Connection& con, const somi::hl7::net::MLLP& mllp, std::unique_ptr<somi::hl7::ACK>& ack)
{
    std::unique_ptr<somi::hl7::Message> rsp;

    OFCondition cond = mllp.recv(con,
        rsp,
        [&](bool valid_data, std::string_view data)
        {
            if (valid_data)
            {
                OFLOG_DEBUG(hl7scuLogger, memory2dump("ACK data: ", data.data(), data.length(), 0, 24));
            }
            else
            {
                OFLOG_INFO(hl7scuLogger, memory2dump("Invalid ACK data: ", data.data(), data.length(), 0, 24));
            }
        });

    if (cond.bad())
        return cond;

    ack = std::make_unique<somi::hl7::ACK>(*rsp);

    return EC_Normal;
}

static OFCondition sendSCU(somi::net::Connection& con, const somi::hl7::net::MLLP& mllp, const std::string& fname)
{
    OFLOG_INFO(hl7scuLogger, "Sending file: " << fname);

    OFCondition cond = EC_Normal;

    somi::hl7::Message msg;
    if (!msg.fromFile(fname))
    {
        OFLOG_ERROR(hl7scuLogger, "Bad HL7 file: " << fname << ": " << cond.text());
        renameFile(fname, ".bad");
        return EC_IllegalParameter;
    }

    somi::hl7::Definition hl7def(msg);

    // читаем режим подтверждения из полей сообщения
    std::string acceptAcknowledgmentType = hl7def.acceptAcknowledgmentType(msg);
    std::string applicationAcknowledgmentType = hl7def.applicationAcknowledgmentType(msg);
    bool acknowledgmentEnhancedMode = !(acceptAcknowledgmentType.empty() && applicationAcknowledgmentType.empty());

    // hl7def.acceptAcknowledgmentType(msg, acceptAcknowledgmentType);
    // hl7def.applicationAcknowledgmentType(msg, applicationAcknowledgmentType);

    OFLOG_INFO(hl7scuLogger,
        "Message " << hl7def.messageControlID(msg) << ", " << hl7def.sendingApp(msg) << ":" << hl7def.sendingFacility(msg)
                   << " -> " << hl7def.receivingApp(msg) << ":" << hl7def.receivingFacility(msg));

    cond = mllp.send(con,
        msg,
        msg.config(),
        [&](std::string_view data)
        {
            OFLOG_DEBUG(hl7scuLogger, memory2dump("Send data: ", data.data(), data.length(), 0, 24));
        });

    if (cond.bad())
    {
        OFLOG_ERROR(hl7scuLogger, "Failed to send HL7 message: " << cond.text());
        return cond;
    }

    // принимаем Accept ACK если стандартный режим подтверждения или расширенный AL/ER/SU
    if (!acknowledgmentEnhancedMode || acceptAcknowledgmentType != "NE")
    {
        OFLOG_INFO(hl7scuLogger, "Receive Accept Acknowledgment for message " << hl7def.messageControlID(msg));

        std::unique_ptr<somi::hl7::ACK> ack;
        cond = recvACK(con, mllp, ack);

        if (cond.bad())
        {
            OFLOG_ERROR(hl7scuLogger, "Failed to receive Accept Acknowledgment message: " << cond.text());
            return cond;
        }

        if (ack->isValidACK(msg.getTriggerEvent()))
        {
            if (!acknowledgmentEnhancedMode)
            {
                if (ack->getAcknowledgmentCode() != "AA")
                {
                    if (ack->getAcknowledgmentCode() == "AR")
                    {
                        cond = makeOFCondition(OFM_somihl7,
                            EHL7Cond_ApplicationReject,
                            OF_error,
                            ("Application Reject: " + ack->getAcknowledgmentCodeReason()).c_str());
                    }
                    else
                    {
                        cond = makeOFCondition(OFM_somihl7,
                            EHL7Cond_ApplicationError,
                            OF_error,
                            ("Application Error: " + ack->getAcknowledgmentCodeReason()).c_str());
                    }
                }
            }
            else
            {
                if (ack->getAcknowledgmentCode() != "CA")
                {
                    if (ack->getAcknowledgmentCode() == "CR")
                    {
                        cond = makeOFCondition(OFM_somihl7,
                            EHL7Cond_CommitReject,
                            OF_error,
                            ("Commit Reject: " + ack->getAcknowledgmentCodeReason()).c_str());
                    }
                    else
                    {
                        cond = makeOFCondition(OFM_somihl7,
                            EHL7Cond_CommitError,
                            OF_error,
                            ("Commit Error: " + ack->getAcknowledgmentCodeReason()).c_str());
                    }
                }
            }
        }
        else
        {
            // received wrong ACK
            cond = EC_SOMI_HL7_InvalidACK;
        }
    }

    if (cond.bad())
    {
        OFLOG_ERROR(hl7scuLogger, "Accept Acknowledgment: " << cond.text());
        return cond;
    }

    // принимаем Application ACK если расширенный режим подтверждения == AL/ER/SU
    if (acknowledgmentEnhancedMode && applicationAcknowledgmentType != "NE")
    {
        OFLOG_INFO(hl7scuLogger, "Receive Application Acknowledgment for message " << hl7def.messageControlID(msg));

        std::unique_ptr<somi::hl7::ACK> ack;
        cond = recvACK(con, mllp, ack);

        if (cond.bad())
        {
            OFLOG_ERROR(hl7scuLogger, "Failed to receive Application Acknowledgment message: " << cond.text());
            return cond;
        }

        if (ack->isValidACK(msg.getTriggerEvent()))
        {
            if (ack->getAcknowledgmentCode() != "AA")
            {
                if (ack->getAcknowledgmentCode() == "AR")
                {
                    cond = makeOFCondition(OFM_somihl7,
                        EHL7Cond_ApplicationReject,
                        OF_error,
                        ("Application Reject: " + ack->getAcknowledgmentCodeReason()).c_str());
                }
                else
                {
                    cond = makeOFCondition(OFM_somihl7,
                        EHL7Cond_ApplicationError,
                        OF_error,
                        ("Application Error: " + ack->getAcknowledgmentCodeReason()).c_str());
                }
            }
        }
        else
        {
            // received wrong ACK
            cond = EC_SOMI_HL7_InvalidACK;
        }
    }

    if (cond.bad())
    {
        OFLOG_ERROR(hl7scuLogger, "Application Acknowledgment: " << cond.text());
        return cond;
    }

    if (cond.good())
    {
        renameFile(fname, ".done");
    }

    return cond;
}

static OFCondition sendMessage(somi::net::Connection& con, const somi::hl7::net::MLLP& mllp, const std::string& fname)
{
    OFCondition cond = EC_Normal;

    /* opt_repeatCount specifies how many times a certain file shall be processed */
    int n = OFstatic_cast(int, opt_repeatCount);

    /* as long as no error occurred and the counter does not equal 0 */
    while ((cond.good()) && n--)
    {
        /* process file (read file, send C-STORE-RQ, receive C-STORE-RSP) */
        cond = sendSCU(con, mllp, fname);
        if (cond.bad())
        {
            if (!opt_haltOnUnsuccessfulSend
                && (cond == EC_SOMI_HL7_CommitError || cond == EC_SOMI_HL7_CommitReject || cond == EC_SOMI_HL7_ApplicationError
                    || cond == EC_SOMI_HL7_ApplicationReject))
            {
                cond = EC_Normal;
            }
        }
    }

    /* return result value */
    return cond;
}
