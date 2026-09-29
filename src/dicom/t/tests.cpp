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

#include <somi/tests/test.h>
#include <somi/dicom/dictionary.h>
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

    // загружаем словарь DICOM, необходимый для разбора именованных тегов
    // в тестах класса somi::dicom::Path
    OFCondition cond = SomiLoadDictionaries();
    if (cond.bad())
        NSDIAG("SomiLoadDictionaries failed: " << cond.text());
}

void end_()
{
#ifndef _MSC_VER
    ::signal(SIGPIPE, prev_sigpipe_handler);
#endif
}

NSTESTMAIN2(begin_, end_);
