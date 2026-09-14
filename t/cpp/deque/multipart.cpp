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
#include <string.h>
#include <cstdlib>
#include <iostream>
#include <ctime>

#include <somi/deque.h>

struct MyContext
{
    bool bStart;
    bool bEof;
    FILE* fd;
    deDoubleEndedByteQueue dq;

    MyContext() : bStart(true), bEof(false), fd(NULL)
    {
    }
};

static const char* _msg_header = "\r\n--DCMESSAGEBOUNDARY\r\nContent-Type: application/dicom\r\n\r\n";  // header
static const char* _msg_footer = "\r\n--DCMESSAGEBOUNDARY--\r\n";                                       // footer

static size_t callback(void* dest, size_t size, size_t nmemb, void* userp)
{
    size_t nBufferSize = size * nmemb;
    MyContext* pCtx = reinterpret_cast<MyContext*> (userp);

    if (pCtx->bStart)
    {
        // first call, add message header
        pCtx->dq.push_back(_msg_header, strlen(_msg_header));
        pCtx->bStart = false;
    }

    // check if we have enough data in the queue, if no try to pre-fetch data from external source
    if (!pCtx->bEof && nBufferSize > pCtx->dq.size())
    {
        // calculate minimal required buffer size
        size_t add_size = nBufferSize <= 65536 ? nBufferSize : 65536;
        char tmpBuf[add_size];
        // try to read data from the file handle
        size_t nRead = fread(tmpBuf, 1, add_size, pCtx->fd);
        if (nRead > 0)
        {
            // okay we did read something push it to the queue
            pCtx->dq.push_back(tmpBuf, nRead);
        }

        if (nRead <= 0)
        {
            // it seems we reached end of the file, add multipart footer message to queue
            pCtx->bEof = true;
            pCtx->dq.push_back(_msg_footer, strlen(_msg_footer));
        }
    }

    // try to pull data from double ended queue
    return pCtx->dq.pop_front(dest, nBufferSize);
}

int main()
{
    std::srand(std::time(nullptr));

    MyContext ctx;

    ctx.fd = fopen("/etc/services", "rb");

    size_t r = 0;
    char buf[65536];

    do
    {
        size_t want_bytes = 1 + ((sizeof(buf) - 1) * std::rand()) / RAND_MAX;
        r = callback(buf, 1, want_bytes, &ctx);

        if (r >= 0)
            fwrite(buf, 1, r, stdout);
    } while (r > 0);

    fclose(ctx.fd);

    return 0;
}
