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

#include <somi/tests/test.h>
#include <somi/dicom/scudcm.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <signal.h>
#include <functional>

OFLogger testLogger = OFLog::getLogger("somi.test.dicom");

NSTESTMANAGER();

#ifndef _MSC_VER
static sighandler_t prev_sigpipe_handler;
#endif

void begin_()
{
#ifndef _MSC_VER
    prev_sigpipe_handler = ::signal(SIGPIPE, SIG_IGN);
#endif

    DcmTLSTransportLayer::initializeOpenSSL();
    somi::dicom::scudcm::initFSM();
}

void end_()
{
#ifndef _MSC_VER
    ::signal(SIGPIPE, prev_sigpipe_handler);
#endif
}

NSTESTMAIN2(begin_, end_);
