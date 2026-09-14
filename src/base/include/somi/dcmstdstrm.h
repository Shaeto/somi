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

#ifndef NSSOMI_STDDCOSTRMF_H
#define NSSOMI_STDDCOSTRMF_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcostrma.h>
#include <dcmtk/dcmdata/dcistrma.h>

#include <somi/deque.h>

#include <istream>
#include <ostream>

/** consumer class that stores data in a std ostream.
 */
class SomiDcmStdStreamConsumer : public DcmConsumer
{
public:
    /** constructor
     *  @param stream pointer to the output std stream
     */
    SomiDcmStdStreamConsumer(std::ostream& stream);

    /// destructor
    virtual ~SomiDcmStdStreamConsumer();

    /** returns the status of the consumer. Unless the status is good,
     *  the consumer will not permit any operation.
     *  @return status, true if good
     */
    bool good() const override;

    /** returns the status of the consumer as an OFCondition object.
     *  Unless the status is good, the consumer will not permit any operation.
     *  @return status, EC_Normal if good
     */
    OFCondition status() const override;

    /** returns true if the consumer is flushed, i.e. has no more data
     *  pending in it's internal state that needs to be flushed before
     *  the stream is closed.
     *  @return true if consumer is flushed, false otherwise
     */
    bool isFlushed() const override;

    /** returns the minimum number of bytes that can be written with the
     *  next call to write(). The DcmObject write methods rely on avail
     *  to return a value > 0 if there is no I/O suspension since certain
     *  data such as tag and length are only written "en bloc", i.e. all
     *  or nothing.
     *  @return minimum of space available in consumer
     */
    offile_off_t avail() const override;

    /** processes as many bytes as possible from the given input block.
     *  @param buf pointer to memory block, must not be NULL
     *  @param buflen length of memory block
     *  @return number of bytes actually processed.
     */
    offile_off_t write(const void* buf, offile_off_t buflen) override;

    /** instructs the consumer to flush its internal content until
     *  either the consumer becomes "flushed" or I/O suspension occurs.
     *  After a call to flush(), a call to write() will produce undefined
     *  behaviour.
     */
    void flush() override;

private:
    /// private unimplemented copy constructor
    SomiDcmStdStreamConsumer(const SomiDcmStdStreamConsumer&);

    /// private unimplemented copy assignment operator
    SomiDcmStdStreamConsumer& operator=(const SomiDcmStdStreamConsumer&);

    /// the stream we're actually writing to
    std::ostream* stream_;

    /// status
    OFCondition status_;
};


/** output stream that writes into a std ostream
 */
class SomiDcmStdOutputStream : public DcmOutputStream
{
public:
    /** constructor
     *  @param stream pointer to the output std stream
     */
    SomiDcmStdOutputStream(std::ostream& stream);

    /// destructor
    virtual ~SomiDcmStdOutputStream();

private:
    /// private unimplemented copy constructor
    SomiDcmStdOutputStream(const SomiDcmStdOutputStream&);

    /// private unimplemented copy assignment operator
    SomiDcmStdOutputStream& operator=(const SomiDcmStdOutputStream&);

    /// the final consumer of the filter chain
    SomiDcmStdStreamConsumer consumer_;
};

/** producer class that reads data from a std istream.
 */
class SomiDcmStdStreamProducer : public DcmProducer
{
public:
    /** constructor
     *  @param stream pointer to the input std stream
     */
    SomiDcmStdStreamProducer(std::istream& stream);

    /** destructor
     */
    virtual ~SomiDcmStdStreamProducer();

    /** returns the status of the producer. Unless the status is good,
     *  the producer will not permit any operation.
     *  @return status, true if good
     */
    bool good() const override;

    /** returns the status of the producer as an OFCondition object.
     *  Unless the status is good, the producer will not permit any operation.
     *  @return status, EC_Normal if good
     */
    OFCondition status() const override;

    /** returns true if the producer is at the end of stream.
     *  @return true if end of stream, false otherwise
     */
    bool eos() override;

    /** returns the minimum number of bytes that can be read with the
     *  next call to read(). The DcmObject read methods rely on avail
     *  to return a value > 0 if there is no I/O suspension since certain
     *  data such as tag and length are only read "en bloc", i.e. all
     *  or nothing.
     *  @return minimum of data available in producer
     */
    offile_off_t avail() override;

    /** reads as many bytes as possible into the given block.
     *  @param buf pointer to memory block, must not be NULL
     *  @param buflen length of memory block
     *  @return number of bytes actually read.
     */
    offile_off_t read(void* buf, offile_off_t buflen) override;

    /** skips over the given number of bytes (or less)
     *  @param skiplen number of bytes to skip
     *  @return number of bytes actually skipped.
     */
    offile_off_t skip(offile_off_t skiplen) override;

    /** resets the stream to the position by the given number of bytes.
     *  @param num number of bytes to putback. If the putback operation
     *    fails, the producer status becomes bad.
     */
    void putback(offile_off_t num) override;

protected:
    /** reads some bytes from the input stream to internal cache
     * @param want_bytes minimal desired cache size
     */
    void precache(offile_off_t want_bytes);

private:
    /// private unimplemented copy constructor
    SomiDcmStdStreamProducer(const SomiDcmStdStreamProducer&);

    /// private unimplemented copy assignment operator
    SomiDcmStdStreamProducer& operator=(const SomiDcmStdStreamProducer&);

    /// the backup buffer
    uint8_t* backup_;

    /// number of bytes read from the backup buffer
    offile_off_t backupIndex_;

    /// index of first valid byte in backup buffer, for putback
    offile_off_t backupStart_;

    /// the stream we're actually writing to
    std::istream* stream_;

    /// status
    OFCondition status_;

    /// true if setEos has been called before
    bool eosflag_;

    std::unique_ptr<somi::dequeue> m_deque;
};

/** input stream that reads from a wef stream
 *  which must be provided by the caller.
 */
class SomiDcmStdInputStream : public DcmInputStream
{
public:
    /** constructor
     *  @param stream pointer to the input web stream
     */
    SomiDcmStdInputStream(std::istream& stream);

    /// destructor
    virtual ~SomiDcmStdInputStream();

    /** creates a new factory object for the current stream
     *  and stream position.  When activated, the factory will be
     *  able to create new DcmInputStream delivering the same
     *  data as the current stream.  Used to defer loading of
     *  value fields until accessed.
     *  If no factory object can be created (e.g. because the
     *  stream is not seekable), returns NULL.
     *  @return pointer to new factory object if successful, NULL otherwise.
     */
    virtual DcmInputStreamFactory* newFactory() const override;

private:
    /// private unimplemented copy constructor
    SomiDcmStdInputStream(const SomiDcmStdInputStream&);

    /// private unimplemented copy assignment operator
    SomiDcmStdInputStream& operator=(const SomiDcmStdInputStream&);

    /// the final producer of the filter chain
    SomiDcmStdStreamProducer producer_;
};


#endif
