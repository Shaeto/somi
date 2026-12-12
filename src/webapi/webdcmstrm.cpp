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

#include <dcmtk/dcmdata/dcerror.h>
#include <somi/webapi/webstream.h>
#include <somi/webapi/webdcmstrm.h>
#include <dcmtk/dcmdata/dcistrma.h>
#include <dcmtk/dcmdata/dcostrma.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stdint.h>
#include <sys/types.h>
#include <somi/deque.h>
#include <algorithm>
#include <cstring>
#include <memory>

namespace somi
{

namespace web
{

DcmStreamConsumer::DcmStreamConsumer(std::shared_ptr<OutputStream> stream) : DcmConsumer(), stream_(stream), status_(EC_Normal)
{
}

DcmStreamConsumer::~DcmStreamConsumer()
{
}

bool DcmStreamConsumer::good() const
{
    return status_.good();
}

OFCondition DcmStreamConsumer::status() const
{
    return status_;
}

bool DcmStreamConsumer::isFlushed() const
{
    return true;
}

offile_off_t DcmStreamConsumer::avail() const
{
    // since we cannot report "unlimited", let's claim that we can still write 2GB.
    // Note that offile_off_t is a signed type.
    return 2147483647L;
}

offile_off_t DcmStreamConsumer::write(const void* buf, offile_off_t buflen)
{
    offile_off_t result = 0;
    if (status_.good() && stream_ && buf && buflen)
    {
        result = OFstatic_cast(offile_off_t, stream_->write(OFstatic_cast(const uint8_t*, buf), OFstatic_cast(size_t, buflen)));
    }
    return result;
}

void DcmStreamConsumer::flush()
{
    // nothing to flush
}

/* ======================================================================= */

DcmOutputStream::DcmOutputStream(std::shared_ptr<OutputStream> stream)
: ::DcmOutputStream(&consumer_)  // safe because DcmOutputStream only stores pointer
, consumer_(stream)
{
}

DcmOutputStream::~DcmOutputStream()
{
    // last attempt to flush stream before file is closed
    flush();
}

/* ======================================================================= */

#define DCMWEBSTREAMPRODUCER_BUFFER_SIZE 1024
#define DCMWEBSTREAMPRODUCER_BACKUP_SIZE 1024
// TODO: investigate absolute maximum of dcmtk putback, i think 1024 is too big backup buffer and very bad for performance

DcmStreamProducer::DcmStreamProducer(std::shared_ptr<InputStream> stream)
: DcmProducer()
, backup_(new uint8_t[DCMWEBSTREAMPRODUCER_BACKUP_SIZE])
, backupIndex_(DCMWEBSTREAMPRODUCER_BACKUP_SIZE)
, backupStart_(DCMWEBSTREAMPRODUCER_BACKUP_SIZE)
, stream_(stream)
, status_(EC_Normal)
, eosflag_(false)
, m_deque(std::make_unique<somi::dequeue>())
{
    std::memset(backup_, 0, DCMWEBSTREAMPRODUCER_BACKUP_SIZE);
}

DcmStreamProducer::~DcmStreamProducer()
{
    delete[] backup_;
}

bool DcmStreamProducer::good() const
{
    return status_.good();
}

OFCondition DcmStreamProducer::status() const
{
    return status_;
}

bool DcmStreamProducer::eos()
{
    return (eosflag_ && (avail() == 0)) || (!status_.good());
}

offile_off_t DcmStreamProducer::avail()
{
    size_t r = DCMWEBSTREAMPRODUCER_BACKUP_SIZE - backupIndex_;

    precache(DCMWEBSTREAMPRODUCER_BUFFER_SIZE);

    offile_off_t min_avail = static_cast<offile_off_t>(r + m_deque->size());

    return min_avail;
}

void DcmStreamProducer::precache(size_t want_bytes)
{
    while (!eosflag_ && status_.good() && m_deque->size() < want_bytes)
    {
        uint8_t buf[DCMWEBSTREAMPRODUCER_BUFFER_SIZE];

        ssize_t r = stream_->read(buf, sizeof(buf));
        if (r < static_cast<ssize_t>(sizeof(buf)))
        {
            // status_ = EC_MemoryExhausted;
            eosflag_ = true;
        }

        if (r > 0)
        {
            m_deque->push_back(buf, static_cast<size_t>(r));
        }
    }
}

offile_off_t DcmStreamProducer::read(void* buf, offile_off_t buflen)
{
    offile_off_t result = 0;

    precache(static_cast<size_t>(buflen));

    if (status_.good() && stream_)
    {
        uint8_t* pDst = reinterpret_cast<uint8_t*>(buf);
        size_t bak_avail_bytes = std::min(static_cast<size_t>(buflen), DCMWEBSTREAMPRODUCER_BACKUP_SIZE - backupIndex_);
        if (bak_avail_bytes)
        {
            std::memcpy(pDst, backup_ + backupIndex_, bak_avail_bytes);
            backupIndex_ += bak_avail_bytes;
            buflen -= static_cast<offile_off_t>(bak_avail_bytes);
            pDst += bak_avail_bytes;
            result += static_cast<offile_off_t>(bak_avail_bytes);
        }

        if (buflen > 0)
        {
            size_t r = m_deque->pop_front(pDst, static_cast<size_t>(buflen));

            if (r > 0)
            {
                // maximum number of bytes we can push to the backup buffer
                size_t bytes_need_backup = std::min(static_cast<size_t>(DCMWEBSTREAMPRODUCER_BACKUP_SIZE), r);
                // pointer to first byte of data we backup
                const uint8_t* pBackSrc = pDst + r - bytes_need_backup;
                // valid bytes in backup cache
                size_t cached = DCMWEBSTREAMPRODUCER_BACKUP_SIZE - backupStart_;
                if (cached > 0 && bytes_need_backup < DCMWEBSTREAMPRODUCER_BACKUP_SIZE)
                {
                    size_t move_size = std::min(cached, DCMWEBSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup);
                    size_t start_move_pos = DCMWEBSTREAMPRODUCER_BACKUP_SIZE - move_size;
                    ssize_t move_dst_pos = static_cast<ssize_t>(DCMWEBSTREAMPRODUCER_BACKUP_SIZE)
                        - static_cast<ssize_t>(bytes_need_backup) - static_cast<ssize_t>(move_size);

                    if (move_dst_pos >= 0 && static_cast<size_t>(move_dst_pos) < start_move_pos)
                    {
                        std::memmove(backup_ + move_dst_pos, backup_ + start_move_pos, move_size);
                        backupStart_ = static_cast<size_t>(move_dst_pos);
                    }
                    else
                        backupStart_ = DCMWEBSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup;
                }
                else
                    backupStart_ = DCMWEBSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup;
                std::memcpy(backup_ + (DCMWEBSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup), pBackSrc, bytes_need_backup);
                backupIndex_ = DCMWEBSTREAMPRODUCER_BACKUP_SIZE;
                result += static_cast<offile_off_t>(r);
            }
        }
    }
    return result;
}

offile_off_t DcmStreamProducer::skip(offile_off_t skiplen)
{
    if (skiplen > 0)
    {
        uint8_t buf[4096];
        offile_off_t skiplen2 = skiplen;
        while (skiplen2)
        {
            offile_off_t want_bytes = std::min(static_cast<offile_off_t>(sizeof(buf)), skiplen2);
            offile_off_t r = read(buf, want_bytes);
            if (r <= 0)
                return (skiplen - skiplen2);
            skiplen2 -= r;
        }
        return skiplen;
    }
    return 0;
}

void DcmStreamProducer::putback(offile_off_t num)
{
    if (num < 0 || (static_cast<ssize_t>(backupIndex_) - num) < static_cast<ssize_t>(backupStart_))
        status_ = EC_PutbackFailed;
    else
        backupIndex_ -= static_cast<size_t>(num);
}

/* ======================================================================= */

DcmInputStream::DcmInputStream(std::shared_ptr<InputStream> stream)
: ::DcmInputStream(&producer_)  // safe because DcmInputStream only stores pointer
, producer_(stream)
{
}

DcmInputStream::~DcmInputStream()
{
}

DcmInputStreamFactory* DcmInputStream::newFactory() const
{
    // we don't support delayed loading from buffer streams
    return NULL;
}

}
}