/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef NSSOMI_DCMSCUCHECKENGINE_H
#define NSSOMI_DCMSCUCHECKENGINE_H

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
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/oflog/oflog.h>

#include <dcmtk/dcmdata/dcfilefo.h>

#include <somi/logfactory.h>
#include <somi/dataobj.h>
#include <somi/classes.h>
#include <somi/dcmscu.h>
#include <somi/dsi.h>
#include <somi/global_path.h>

#include <memory>


#include <list>
#include <map>
#include <string>

class dcmScuCheckEngine
{
    const char* _localAE;
    const char* _dstAE;
    const char* _dstHost;
    unsigned int _dstPort;
    Uint32 _timeout;
    bool _stop;
    bool _onlyVerification;

    OFCondition _checkSOP(const char* sop, bool getparams = false);

protected:
public:
    typedef STD_NAMESPACE list<STD_NAMESPACE string> tListTransferSyntaxes;
    typedef STD_NAMESPACE map<STD_NAMESPACE string, tListTransferSyntaxes> tMapSOPClasses;

    tMapSOPClasses sopClasses;
    int pdu_size;
    std::string classUID;
    std::string versionName;
    std::string applicationContextName;
    std::string respondingAPTitle;
    OFCondition lastCond;

#ifdef WITH_OPENSSL
    bool _secure_connection;
    somi::list _additionalCipherSuites;
    somi::list _trustedCertificateFiles;
    somi::list _trustedCertificateDirs;
    std::string _dhparam;
    std::string _passwd;
    std::string _privateKeyFile;
    std::string _certificateFile;
    std::string _ciphersuites;
    DcmTLSSecurityProfile _tlsProfile;
    DcmCertificateVerification _certVerification;
#endif


public:
    dcmScuCheckEngine(const char* localAE, const char* dstAE, const char* dstHost, unsigned int dstPort, Uint32 timeout)
    : _localAE(localAE)
    , _dstAE(dstAE)
    , _dstHost(dstHost)
    , _dstPort(dstPort)
    , _timeout(timeout)
    , _stop(false)
#ifdef WITH_OPENSSL
    , _secure_connection(false)
#endif
    {
    }

#ifdef WITH_OPENSSL
    somi::list& trustedCertificateFiles()
    {
        return _trustedCertificateFiles;
    }

    somi::list& trustedCertificateDirs()
    {
        return _trustedCertificateDirs;
    }

    somi::list& additionalCipherSuites()
    {
        return _additionalCipherSuites;
    }

    void setSecurityParam(bool secure_connection,
        [[maybe_unused]] DcmTLSSecurityProfile profile,
        const char* dhparam,
        const char* passwd,
        const char* privateKeyFile,
        const char* certificateFile,
        DcmCertificateVerification certVerification)
    {
        _secure_connection = secure_connection;

        if (dhparam)
            _dhparam = dhparam;
        if (passwd)
            _passwd = passwd;
        if (privateKeyFile)
            _privateKeyFile = privateKeyFile;
        if (certificateFile)
            _certificateFile = certificateFile;
        _certVerification = certVerification;
    }
#endif

    OFCondition Run();
    void ForceStop()
    {
        _stop = true;
    }

    virtual void onStart()
    {
    }
    virtual void onProgress([[maybe_unused]] int percent)
    {
    }
    virtual void onStop()
    {
    }

    void getJSON(std::string& json) const;
};


#endif /*NSSOMI_DCMSCUCHECKENGINE_H*/
