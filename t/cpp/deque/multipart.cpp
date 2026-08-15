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
