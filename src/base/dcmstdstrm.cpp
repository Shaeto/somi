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
#include <somi/dcmstdstrm.h>
#include <dcmtk/dcmdata/dcistrma.h>
#include <dcmtk/dcmdata/dcostrma.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stdint.h>
#include <sys/types.h>
#include <somi/deque.h>
#include <algorithm>
#include <cstring>
#include <istream>
#include <memory>

SomiDcmStdStreamConsumer::SomiDcmStdStreamConsumer(std::ostream& stream) : DcmConsumer(), status_(EC_Normal)
{
    stream_ = &stream;
}

SomiDcmStdStreamConsumer::~SomiDcmStdStreamConsumer()
{
}

bool SomiDcmStdStreamConsumer::good() const
{
    return status_.good();
}

OFCondition SomiDcmStdStreamConsumer::status() const
{
    return status_;
}

bool SomiDcmStdStreamConsumer::isFlushed() const
{
    return true;
}

offile_off_t SomiDcmStdStreamConsumer::avail() const
{
    // since we cannot report "unlimited", let's claim that we can still write 2GB.
    // Note that offile_off_t is a signed type.
    return 2147483647L;
}

offile_off_t SomiDcmStdStreamConsumer::write(const void* buf, offile_off_t buflen)
{
    if (status_.good() && stream_ && buf && buflen)
    {
        if (stream_->write(static_cast<const char*>(buf), buflen).bad())
            return 0;
    }
    return buflen;
}

void SomiDcmStdStreamConsumer::flush()
{
    // nothing to flush
}

/* ======================================================================= */

SomiDcmStdOutputStream::SomiDcmStdOutputStream(std::ostream& stream)
: DcmOutputStream(&consumer_)  // safe because DcmOutputStream only stores pointer
, consumer_(stream)
{
}

SomiDcmStdOutputStream::~SomiDcmStdOutputStream()
{
    // last attempt to flush stream before file is closed
    flush();
}

/* ======================================================================= */

#define DCMSTDSTREAMPRODUCER_BUFFER_SIZE 64
#define DCMSTDSTREAMPRODUCER_BACKUP_SIZE 64

SomiDcmStdStreamProducer::SomiDcmStdStreamProducer(std::istream& stream)
: DcmProducer()
, backup_(new uint8_t[DCMSTDSTREAMPRODUCER_BACKUP_SIZE])
, backupIndex_(DCMSTDSTREAMPRODUCER_BACKUP_SIZE)
, backupStart_(DCMSTDSTREAMPRODUCER_BACKUP_SIZE)
, status_(EC_Normal)
, eosflag_(false)
, m_deque(std::make_unique<somi::dequeue>())
{
    stream_ = &stream;
    std::memset(backup_, 0, DCMSTDSTREAMPRODUCER_BACKUP_SIZE);
}

SomiDcmStdStreamProducer::~SomiDcmStdStreamProducer()
{
    delete[] backup_;
}

bool SomiDcmStdStreamProducer::good() const
{
    return status_.good();
}

OFCondition SomiDcmStdStreamProducer::status() const
{
    return status_;
}

bool SomiDcmStdStreamProducer::eos()
{
    return (eosflag_ && (avail() == 0)) || (!status_.good());
}

offile_off_t SomiDcmStdStreamProducer::avail()
{
    offile_off_t r = DCMSTDSTREAMPRODUCER_BACKUP_SIZE - backupIndex_;

    precache(DCMSTDSTREAMPRODUCER_BUFFER_SIZE);

    offile_off_t min_avail = r + static_cast<offile_off_t>(m_deque->size());

    return min_avail;
}

void SomiDcmStdStreamProducer::precache(offile_off_t want_bytes)
{
    while (!eosflag_ && status_.good() && static_cast<offile_off_t>(m_deque->size()) < want_bytes)
    {
        uint8_t buf[DCMSTDSTREAMPRODUCER_BUFFER_SIZE];

        stream_->read(reinterpret_cast<char*>(buf), sizeof(buf));

        if (*stream_)
        {
            m_deque->push_back(buf, sizeof(buf));
        }
        else
        {
            if (stream_->gcount() > 0)
                m_deque->push_back(buf, static_cast<size_t>(stream_->gcount()));
            eosflag_ = true;
        }
    }
}

offile_off_t SomiDcmStdStreamProducer::read(void* buf, offile_off_t buflen)
{
    offile_off_t result = 0;

    precache(buflen);

    if (status_.good() && stream_ && buflen >= 0)
    {
        uint8_t* pDst = reinterpret_cast<uint8_t*>(buf);
        size_t bak_avail_bytes
            = std::min(static_cast<size_t>(buflen), static_cast<size_t>(DCMSTDSTREAMPRODUCER_BACKUP_SIZE - backupIndex_));
        if (bak_avail_bytes)
        {
            std::memcpy(pDst, backup_ + backupIndex_, bak_avail_bytes);
            backupIndex_ += static_cast<ssize_t>(bak_avail_bytes);
            buflen -= static_cast<ssize_t>(bak_avail_bytes);
            pDst += bak_avail_bytes;
            result += static_cast<ssize_t>(bak_avail_bytes);
        }

        if (buflen > 0)
        {
            size_t r = m_deque->pop_front(pDst, static_cast<size_t>(buflen));

            if (r > 0)
            {
                // maximum number of bytes we can push to the backup buffer
                size_t bytes_need_backup = std::min(static_cast<size_t>(DCMSTDSTREAMPRODUCER_BACKUP_SIZE), r);
                // pointer to first byte of data we backup
                const uint8_t* pBackSrc = pDst + r - bytes_need_backup;
                // valid bytes in backup cache
                size_t cached = static_cast<size_t>(DCMSTDSTREAMPRODUCER_BACKUP_SIZE - backupStart_);
                if (cached > 0 && bytes_need_backup < DCMSTDSTREAMPRODUCER_BACKUP_SIZE)
                {
                    size_t move_size = std::min(cached, DCMSTDSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup);
                    size_t start_move_pos = DCMSTDSTREAMPRODUCER_BACKUP_SIZE - move_size;
                    ssize_t move_dst_pos = DCMSTDSTREAMPRODUCER_BACKUP_SIZE - static_cast<ssize_t>(bytes_need_backup)
                        - static_cast<ssize_t>(move_size);

                    if (move_dst_pos >= 0 && static_cast<size_t>(move_dst_pos) < start_move_pos)
                    {
                        std::memmove(backup_ + move_dst_pos, backup_ + start_move_pos, move_size);
                        backupStart_ = move_dst_pos;
                    }
                    else
                        backupStart_ = DCMSTDSTREAMPRODUCER_BACKUP_SIZE - static_cast<offile_off_t>(bytes_need_backup);
                }
                else
                    backupStart_ = DCMSTDSTREAMPRODUCER_BACKUP_SIZE - static_cast<offile_off_t>(bytes_need_backup);
                std::memcpy(backup_ + (DCMSTDSTREAMPRODUCER_BACKUP_SIZE - bytes_need_backup), pBackSrc, bytes_need_backup);
                backupIndex_ = DCMSTDSTREAMPRODUCER_BACKUP_SIZE;
                result += static_cast<ssize_t>(r);
            }
        }
    }
    return result;
}

offile_off_t SomiDcmStdStreamProducer::skip(offile_off_t skiplen)
{
    if (skiplen > 0)
    {
        uint8_t buf[4096];
        ssize_t skiplen2 = skiplen;
        while (skiplen2)
        {
            ssize_t want_bytes = std::min(static_cast<ssize_t>(sizeof(buf)), skiplen2);
            ssize_t r = read(buf, want_bytes);
            if (r <= 0)
                return (skiplen - skiplen2);
            skiplen2 -= r;
        }
        return skiplen;
    }
    return 0;
}

void SomiDcmStdStreamProducer::putback(offile_off_t num)
{
    if (num < 0 || (backupIndex_ - num) < backupStart_)
        status_ = EC_PutbackFailed;
    else
        backupIndex_ -= num;
}

/* ======================================================================= */

SomiDcmStdInputStream::SomiDcmStdInputStream(std::istream& stream)
: DcmInputStream(&producer_)  // safe because DcmInputStream only stores pointer
, producer_(stream)
{
}

SomiDcmStdInputStream::~SomiDcmStdInputStream()
{
}

DcmInputStreamFactory* SomiDcmStdInputStream::newFactory() const
{
    // we don't support delayed loading from buffer streams
    return NULL;
}
