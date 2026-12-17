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

#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcvruv.h>
#include <dcmtk/dcmdata/dcbytstr.h>
#include <dcmtk/dcmdata/dcchrstr.h>
#include <dcmtk/dcmdata/dcvrsv.h>
#include <dcmtk/dcmdata/dcvrfd.h>
#include <dcmtk/dcmdata/dcvrss.h>
#include <dcmtk/dcmdata/dcvrus.h>
#include <dcmtk/dcmdata/dcvrsl.h>
#include <dcmtk/dcmdata/dcvrul.h>
#include <dcmtk/dcmdata/dcvrfl.h>
#include <errno.h>
#include <somi/base/error.h>
#include <somi/error.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofvector.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#ifndef _MSC_VER
#include <inttypes.h>
#endif

#include <somi/dsi.h>
#include <somi/utils/sysutils.h>
#include <somi/utils/fmt.h>
#include <bit>
#include <cstring>
#include <functional>
#include <iosfwd>
#include <vector>

#ifndef _DSI_NO_DCMTK_
#include <somi/utils/urlstring.h>
#endif

#ifdef _MSC_VER
#ifndef strncasecmp
#define strncasecmp _strnicmp
#endif
#endif

namespace somi
{

namespace dsi
{

#ifndef _DSI_NO_DCMTK_
DsiEVR DcmEVRToDsi(DcmEVR evr)
{
    switch (evr)
    {
        case EVR_AE:
            return DSI_EVR_AE;
        case EVR_AS:
            return DSI_EVR_AS;
        case EVR_AT:
            return DSI_EVR_AT;
        case EVR_CS:
            return DSI_EVR_CS;
        case EVR_DA:
            return DSI_EVR_DA;
        case EVR_DS:
            return DSI_EVR_DS;
        case EVR_DT:
            return DSI_EVR_DT;
        case EVR_FL:
            return DSI_EVR_FL;
        case EVR_FD:
            return DSI_EVR_FD;
        case EVR_IS:
            return DSI_EVR_IS;
        case EVR_LO:
            return DSI_EVR_LO;
        case EVR_LT:
            return DSI_EVR_LT;
        case EVR_OB:
            return DSI_EVR_OB;
        case EVR_OD:
            return DSI_EVR_OD;
        case EVR_OF:
            return DSI_EVR_OF;
        case EVR_OW:
            return DSI_EVR_OW;
        case EVR_PN:
            return DSI_EVR_PN;
        case EVR_SH:
            return DSI_EVR_SH;
        case EVR_SL:
            return DSI_EVR_SL;
        case EVR_SQ:
            return DSI_EVR_SQ;
        case EVR_SS:
            return DSI_EVR_SS;
        case EVR_ST:
            return DSI_EVR_ST;
        case EVR_TM:
            return DSI_EVR_TM;
        case EVR_UC:
            return DSI_EVR_UC;
        case EVR_UI:
            return DSI_EVR_UI;
        case EVR_UL:
            return DSI_EVR_UL;
        case EVR_UR:
            return DSI_EVR_UR;
        case EVR_US:
            return DSI_EVR_US;
        case EVR_UT:
            return DSI_EVR_UT;
        case EVR_UN:
            return DSI_EVR_UN;
        case EVR_SV:
            return DSI_EVR_SV;
        case EVR_UV:
            return DSI_EVR_UV;
        case EVR_OV:
            return DSI_EVR_OV;
        case EVR_OL:
            return DSI_EVR_OL;
        default:;
    }

    return DSI_EVR_UNKNOWN;
}

static inline DcmEVR DsiEVRToDcm(DsiEVR evr)
{
    switch (evr)
    {
        case DSI_EVR_AE:
            return EVR_AE;
        case DSI_EVR_AS:
            return EVR_AS;
        case DSI_EVR_AT:
            return EVR_AT;
        case DSI_EVR_CS:
            return EVR_CS;
        case DSI_EVR_DA:
            return EVR_DA;
        case DSI_EVR_DS:
            return EVR_DS;
        case DSI_EVR_DT:
            return EVR_DT;
        case DSI_EVR_FL:
            return EVR_FL;
        case DSI_EVR_FD:
            return EVR_FD;
        case DSI_EVR_IS:
            return EVR_IS;
        case DSI_EVR_LO:
            return EVR_LO;
        case DSI_EVR_LT:
            return EVR_LT;
        case DSI_EVR_OB:
            return EVR_OB;
        case DSI_EVR_OD:
            return EVR_OD;
        case DSI_EVR_OF:
            return EVR_OF;
        case DSI_EVR_OW:
            return EVR_OW;
        case DSI_EVR_PN:
            return EVR_PN;
        case DSI_EVR_SH:
            return EVR_SH;
        case DSI_EVR_SL:
            return EVR_SL;
        case DSI_EVR_SQ:
            return EVR_SQ;
        case DSI_EVR_SS:
            return EVR_SS;
        case DSI_EVR_ST:
            return EVR_ST;
        case DSI_EVR_TM:
            return EVR_TM;
        case DSI_EVR_UC:
            return EVR_UC;
        case DSI_EVR_UI:
            return EVR_UI;
        case DSI_EVR_UL:
            return EVR_UL;
        case DSI_EVR_UR:
            return EVR_UR;
        case DSI_EVR_US:
            return EVR_US;
        case DSI_EVR_UT:
            return EVR_UT;
        case DSI_EVR_UN:
            return EVR_UN;
        case DSI_EVR_SV:
            return EVR_SV;
        case DSI_EVR_UV:
            return EVR_UV;
        case DSI_EVR_OV:
            return EVR_OV;
        case DSI_EVR_OL:
            return EVR_OL;
        default:;
    }

    return EVR_UNKNOWN;
}
#endif

node::node(item_type_t item_type) noexcept
{
    m_free_tags = false;
    m_free_strs = false;
    m_free_values = false;

    m_tags = nullptr;
    m_num_tags = 0;
    m_tags_size = 0;

    m_strs = nullptr;
    m_num_strs = 0;
    m_strs_size = 0;

    m_values = nullptr;
    m_values_buf_size = 0;
    m_values_size = 0;

    m_type = item_type;

    m_is_attached = false;
}

node::node(const node& that) noexcept
{
    m_free_tags = false;
    m_free_strs = false;
    m_free_values = false;

    m_tags = nullptr;
    m_num_tags = 0;
    m_tags_size = 0;

    m_strs = nullptr;
    m_num_strs = 0;
    m_strs_size = 0;

    m_values = nullptr;
    m_values_buf_size = 0;
    m_values_size = 0;

    m_type = that.m_type;

    m_is_attached = false;

    (*this) += that;
}

node::node(node&& that) noexcept : node(that.m_type)
{
    // capture flags
    m_free_tags = that.m_free_tags;
    that.m_free_tags = false;
    m_free_strs = that.m_free_strs;
    that.m_free_strs = false;
    m_free_values = that.m_free_values;
    that.m_free_values = false;

    // capture tags
    m_tags = that.m_tags;
    that.m_tags = nullptr;
    m_num_tags = that.m_num_tags;
    that.m_num_tags = 0;
    m_tags_size = that.m_tags_size;
    that.m_tags_size = 0;

    // capture strs
    m_strs = that.m_strs;
    that.m_strs = nullptr;
    m_num_strs = that.m_num_strs;
    that.m_num_strs = 0;
    m_strs_size = that.m_strs_size;
    that.m_strs_size = 0;

    // capture data
    m_values = that.m_values;
    that.m_values = nullptr;
    m_values_buf_size = that.m_values_buf_size;
    that.m_values_buf_size = 0;
    m_values_size = that.m_values_size;
    that.m_values_size = 0;

    m_is_attached = that.m_is_attached;
}

const node& node::attach(const node& that)
{
    close();

    // capture tags
    m_tags = that.m_tags;
    m_num_tags = that.m_num_tags;
    m_tags_size = that.m_tags_size;

    // capture strs
    m_strs = that.m_strs;
    m_num_strs = that.m_num_strs;
    m_strs_size = that.m_strs_size;

    // capture data
    m_values = that.m_values;
    m_values_buf_size = that.m_values_buf_size;
    m_values_size = that.m_values_size;

    m_type = that.m_type;

    m_is_attached = true;

    return *this;
}

void node::clear()
{
    close();
    create();
}

void node::close()
{
    if (!m_is_attached)
    {
        // free tags containers
        if (m_tags)
        {
            for (unsigned int i = 0; i < m_num_tags; i++)
            {
                if (hasContainer(m_tags[i]))
                {
                    if (m_tags[i].container)
                        delete m_tags[i].container;
                    //			m_tags[i].flags&= ~DSI_FLAG_DSI_OBJ;
                }
            }
        }
        m_num_tags = 0;

        if (m_free_tags)
        {
            if (m_tags)
            {
                free(m_tags);
            }
        }
        m_tags = nullptr;

        if (m_strs)
        {
            // free strs containers
            for (unsigned int i = 0; i < m_num_strs; i++)
            {
                if (hasContainer(m_strs[i]))
                {
                    if (m_strs[i].container)
                        delete m_strs[i].container;
                    //			m_strs[i].flags&= ~DSI_FLAG_DSI_OBJ;
                }
            }
        }
        m_num_strs = 0;

        if (m_free_strs)
        {
            if (m_strs)
            {
                free(m_strs);
            }
        }
        m_strs = nullptr;

        if (m_free_values)
        {
            if (m_values)
            {
                free(m_values);
            }
        }
    }
    else
    {
        m_num_tags = 0;
        m_tags = nullptr;
        m_num_strs = 0;
        m_strs = nullptr;
    }

    m_values = nullptr;
    m_values_buf_size = 0;

    m_free_tags = false;
    m_free_strs = false;
    m_free_values = false;

    m_tags_size = 0;
    m_strs_size = 0;
    m_values_size = 0;

    m_is_attached = false;
}

node::~node()
{
    close();
}

bool node::create(unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    m_is_attached = false;

    m_values_size = 0;
    m_values_buf_size = (val_buf_size < 10000000) ? val_buf_size : 2048;
    if (m_values_buf_size)
    {
        m_values = reinterpret_cast<unsigned char*>(malloc(m_values_buf_size));
        if (m_values == nullptr)
            return false;
        m_free_values = true;
    }
    else
    {
        m_values = nullptr;
        m_free_values = false;
    }

    m_num_tags = 0;
    m_tags_size = (tag_buf_size < 1000000) ? tag_buf_size : 2048;
    if (m_tags_size)
    {
        // align tags buffer size
        m_tags_size
            = sizeof(somi::dsi::tag_item) * ((m_tags_size + sizeof(somi::dsi::tag_item) - 1) / sizeof(somi::dsi::tag_item));
        m_tags = reinterpret_cast<somi::dsi::tag_item*>(malloc(m_tags_size));
        if (m_tags == nullptr)
            return false;
        m_free_tags = true;
    }
    else
    {
        m_tags = nullptr;
        m_free_tags = false;
    }

    m_num_strs = 0;
    m_strs_size = (str_buf_size < 1000000) ? str_buf_size : 2048;
    if (m_strs_size)
    {
        // align tags buffer size
        m_strs_size
            = sizeof(somi::dsi::str_item) * ((m_strs_size + sizeof(somi::dsi::str_item) - 1) / sizeof(somi::dsi::str_item));
        m_strs = reinterpret_cast<somi::dsi::str_item*>(malloc(m_strs_size));
        if (m_strs == nullptr)
            return false;
        m_free_strs = true;
    }
    else
    {
        m_strs = nullptr;
        m_free_strs = false;
    }

    return true;
}

#ifndef _DSI_NO_DCMTK_

OFCondition node::createFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter)
{
    if (!isMap())
        return EC_IllegalCall;

    if (!create())
        return EC_InternalError;

    unsigned long numOfElements = object->card();

    unsigned long i = 0;
    while (i < numOfElements)
    {
        // determine current element
        DcmElement* element = object->getElement(i);

        if (element)
            addDcmElement(*element, filter);

        i++;
    }

    return EC_Normal;
}

OFCondition node::updateFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter)
{
    if (!isMap())
        return EC_IllegalCall;

    // удаляем все значения
    for (unsigned int i = 0; i < m_num_tags; i++)
    {
        if (hasContainer(m_tags[i]))
        {
            if (m_tags[i].container)
                delete m_tags[i].container;
        }
    }
    m_num_tags = 0;

    unsigned long numOfElements = object->card();

    unsigned long i = 0;
    while (i < numOfElements)
    {
        // determine current element
        DcmElement* element = object->getElement(i);

        if (element)
            addDcmElement(*element, filter);

        i++;
    }

    return EC_Normal;
}

OFCondition node::addFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter)
{
    if (!isMap())
        return EC_IllegalCall;

    if (m_is_attached)
        return EC_InternalError;

    if (!m_tags)
        return EC_InternalError;

    unsigned long numOfElements = object->card();

    unsigned long i = 0;
    while (i < numOfElements)
    {
        // determine current element
        DcmElement* element = object->getElement(i);

        if (element)
            addDcmElement(*element, filter);

        i++;
    }

    return EC_Normal;
}

OFCondition node::createFromSeq(DcmSequenceOfItems* seq, const std::function<bool(const DcmTag&)>& filter)
{
    if (!isArray())
        return EC_IllegalCall;

    if (!create())
        return EC_MemoryExhausted;

    unsigned long numOfItems = seq->card();

    unsigned long i = 0;
    while (i < numOfItems)
    {
        // determine current element
        DcmItem* item = seq->getItem(i);

        node* container = setMap(static_cast<unsigned int>(i), true);
        if (!container)
            continue;

        unsigned long j = 0;
        unsigned long numOfElements = item->card();
        while (j < numOfElements)
        {
            DcmElement* element = item->getElement(j);

            if (element)
                container->addDcmElement(*element, filter);

            j++;
        }
        i++;
    }

    return EC_Normal;
}

OFCondition node::createFromDicom(const std::string& fileName,
    const E_FileReadMode readMode,
    const E_TransferSyntax xfer,
    bool addMeta,
    const std::function<bool(const DcmTag&)>& filter)
{
    DcmFileFormat dfile;

    OFCondition cond = dfile.loadFile(fileName.c_str(), xfer, EGL_noChange, 4096, readMode);

    if (!cond.good())
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Can't read dicom file '") + fileName + "' : " + cond.text()).c_str());
    }

    DcmDataset* dset = dfile.getDataset();

    cond = createFromDataset(dset, filter);
    if (cond.good() && addMeta && dfile.getMetaInfo())
    {
        cond = addFromDataset(dfile.getMetaInfo(), filter);
    }

    return cond;
}
#endif

OFCondition node::read(const std::string& fileName, bool lock_file)
{
    FILE* f = fopen(fileName.c_str(), "rb");

    if (!f)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Can't open file '") + fileName + "', errno=" + std::to_string(errno)).c_str());
    }

    OFCondition cond = read(f, lock_file);

    if (!cond.good())
    {
        fclose(f);
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Failed to open '") + fileName + "' : " + cond.text()).c_str());
    }

    fclose(f);

    return cond;
}

OFCondition node::read(FILE* file, bool lock_file)
{
    uint32_t len;
    long pos = 0;
    SomiFileLocker locker;

    if (lock_file)
    {
        locker.setLock(fileno(file), false);
    }

    pos = ftell(file);

    if (pos < 0)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Can't get position in the file, errno=") + std::to_string(errno)).c_str());
    }

    if (pos == 0)
    {
        // verify file integrity and version
        uint32_t version[2];

        if (fread(&version, sizeof(version), 1, file) != 1)
        {
            return makeOFCondition(OFM_somibase,
                EBaseCond_DSIError,
                OF_error,
                (std::string("Can't fread DSI magic and version, errno=") + std::to_string(errno)).c_str());
        }

        if (version[0] != DSI_MAGIC || version[1] > DSI_CURRENT_VERSION)
        {
            return makeOFCondition(OFM_somibase,
                EBaseCond_DSIError,
                OF_error,
                (std::string("bad version [") + std::to_string(version[1]) + "] or magic number [" + std::to_string(version[0])
                    + "]")
                    .c_str());
        }
        pos = sizeof(version);
    }

    if (fread(&len, sizeof(len), 1, file) != 1)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Can't fread item size, errno=") + std::to_string(errno)).c_str());
    }

    unsigned char* data = reinterpret_cast<unsigned char*>(malloc(len + 1));
    if (!data)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("malloc(") + std::to_string(len + 1) + ") failed").c_str());
    }
    data[len] = 0;

    if (fseek(file, pos, SEEK_SET) < 0)
    {
        free(data);
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("fseek (") + std::to_string(pos) + ") failed, errno=" + std::to_string(errno)).c_str());
    }
    if (fread(data, len, 1, file) != 1)
    {
        free(data);
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("fread (") + std::to_string(len) + ") failed, errno=" + std::to_string(errno)).c_str());
    }
    locker.unlock();

    return read(data, len, true);
}

OFCondition node::read(unsigned char* ptr, size_t len, bool need_free)
{
    close();

    if (ptr == nullptr)
    {
        return makeOFCondition(OFM_somibase, EBaseCond_DSIError, OF_error, "read, nullptr pointer to data");
    }

    //	len = TAG_DISK_SIZE;
    if (len < 16)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("read, bad item length = ") + std::to_string(len)).c_str());
    }

    unsigned char* end_ptr = ptr + len;
    m_num_tags = (reinterpret_cast<uint32_t*>(ptr))[1];
    if (m_num_tags > DSI_MAX_RECORDS)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("bad number of int records = ") + std::to_string(m_num_tags)).c_str());
    }
    m_num_strs = (reinterpret_cast<uint32_t*>(ptr))[2];
    if (m_num_strs > DSI_MAX_RECORDS)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("bad number of str records = ") + std::to_string(m_num_strs)).c_str());
    }

    unsigned char* chunk_ptr = ptr + sizeof(uint32_t) * 4;
    if (m_num_tags)
    {
        m_tags_size = m_num_tags * sizeof(somi::dsi::tag_item);
        m_tags = reinterpret_cast<somi::dsi::tag_item*>(malloc(m_tags_size));
        if (m_tags == nullptr)
            return EC_MemoryExhausted;

        for (unsigned int t = 0; t < m_num_tags; t++)
        {
            somi::dsi::tag_item& tag_ = m_tags[t];

            unsigned char* data_ = chunk_ptr + t * TAG_DISK_SIZE;
            if ((data_ + TAG_DISK_SIZE) > end_ptr)
                return EC_MemoryExhausted;
            tag_.config = tag_item_flags_t(std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[0])));
            tag_.name = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[4]));
            tag_.offset = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[8]));
            tag_.len = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[12]));
            tag_.multiplicy = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[16]));
            tag_.container = nullptr;

            if ((tag_.offset + tag_.len) > len)
                // выход значения за массив входных данных
                return EC_MemoryExhausted;
        }
        m_free_tags = true;
    }
    else
    {
        m_tags = nullptr;
        m_tags_size = 0;
        m_free_tags = false;
    }

    chunk_ptr += m_num_tags * TAG_DISK_SIZE;

    if (m_num_strs)
    {
        m_strs_size = m_num_strs * sizeof(somi::dsi::str_item);
        m_strs = reinterpret_cast<somi::dsi::str_item*>(malloc(m_strs_size));
        if (m_strs == nullptr)
            return EC_MemoryExhausted;
        for (unsigned int t = 0; t < m_num_strs; t++)
        {
            somi::dsi::str_item& str_ = m_strs[t];

            unsigned char* data_ = chunk_ptr + t * STR_DISK_SIZE;
            if ((data_ + STR_DISK_SIZE) > end_ptr)
                return EC_MemoryExhausted;
            str_.config = str_item_flags_t(std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[0])));
            str_.name_off = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[4]));
            str_.name_len = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[8]));
            str_.offset = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[12]));
            str_.len = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[16]));
            str_.multiplicy = std::bit_cast<uint32_t>(*reinterpret_cast<const uint32_t*>(&data_[20]));
            str_.container = nullptr;
            if ((str_.offset + str_.len) > len || (str_.name_off + str_.name_len) > len)
                // выход значения или имени за массив входных данных
                return EC_MemoryExhausted;
        }
        m_free_strs = true;
    }
    else
    {
        m_strs = nullptr;
        m_strs_size = 0;
        m_free_strs = false;
    }

    // unsigned int read_values_off = sizeof(uint32_t)*4+m_num_tags*TAG_DISK_SIZE+m_num_strs*STR_DISK_SIZE;
    chunk_ptr += m_num_strs * STR_DISK_SIZE;
    unsigned int size = 0;

    for (unsigned int i = 0; i < m_num_tags; i++)
    {
        if (isScalar(m_tags[i]))
        {
            size += m_tags[i].len;
        }
    }
    for (unsigned int i = 0; i < m_num_strs; i++)
    {
        if (isScalar(m_strs[i]))
        {
            size += m_strs[i].len;
            size += m_strs[i].name_len;
        }
        else
        {
            size += m_strs[i].name_len;
        }
    }

    m_values_buf_size = (size + 15) & ~static_cast<unsigned int>(0xF);

    //    if (size == 0 && m_num_strs) {
    //	somiVLOG_ERR("Alarm! Zero memory buffer! size=%d", size);
    //    }

    if (m_values_buf_size)
    {
        m_values = reinterpret_cast<unsigned char*>(malloc(m_values_buf_size));
        m_free_values = true;
    }
    else
    {
        m_free_values = false;
        m_values = nullptr;
    }

    // copy items
    m_values_size = 0;
    for (unsigned int i = 0; i < m_num_tags; i++)
    {
        if (somi::dsi::isScalar(m_tags[i]))
        {
            if (m_values)
            {
                unsigned int s = m_tags[i].len;
                memcpy(m_values + m_values_size, chunk_ptr + m_tags[i].offset, s);
                m_tags[i].offset = m_values_size;
                m_values_size += s;
            }
        }
        else if (somi::dsi::isMap(m_tags[i]) || somi::dsi::isArray(m_tags[i]))
        {
            node* dsi = new node(m_tags[i].config.bits.item_type);
            // printf("read TAG SUBOBJ from %08x, %d, %08x to %08x\n", m_values+m_tags[i].offset, m_tags[i].len, 0, dsi);
            if (!dsi->read(chunk_ptr + m_tags[i].offset, m_tags[i].len, false).good())
            {
                // somiVLOG_ERR("Can't allocated tag container [%d]", m_tags[i].name);
                delete dsi;
                // снимаем права контейнера с испорченного тэга
                m_tags[i].config.bits.item_type = item_type_t::NONE;
                m_tags[i].config.bits.data_type = data_type_t::NONE;
            }
            else
            {
                m_tags[i].container = dsi;
            }
        }
    }

    if (m_values)
    {
        for (unsigned int i = 0; i < m_num_strs; i++)
        {
            if (isScalar(m_strs[i]))
            {
                unsigned int s1 = m_strs[i].len;
                unsigned int s2 = m_strs[i].name_len;

                // copy str item value
                memcpy(m_values + m_values_size, chunk_ptr + m_strs[i].offset, s1);
                m_strs[i].offset = m_values_size;
                m_values_size += s1;

                // copy str item name
                memcpy(m_values + m_values_size, chunk_ptr + m_strs[i].name_off, s2);
                m_strs[i].name_off = m_values_size;
                m_values_size += s2;
            }
            else if (somi::dsi::isMap(m_strs[i]) || somi::dsi::isArray(m_strs[i]))
            {
                unsigned int s = m_strs[i].name_len;

                // copy str item name
                memcpy(m_values + m_values_size, chunk_ptr + m_strs[i].name_off, s);
                m_strs[i].name_off = m_values_size;
                m_values_size += s;

                node* dsi = new node(m_strs[i].config.bits.item_type);
                // somiVLOG_DEBUG("read STR SUBOBJ from %08x, %d, %08x", m_values+m_strs[i].offset, m_strs[i].len,
                // GetCurrentThreadId());
                if (!dsi->read(chunk_ptr + m_strs[i].offset, m_strs[i].len, false).good())
                {
                    // somiVLOG_ERR("Can't allocated str container [off:%d]", m_strs[i].name_off);
                    delete dsi;
                    // снимаем права контейнера с испорченного значения
                    m_strs[i].config.bits.item_type = item_type_t::NONE;
                    m_strs[i].config.bits.data_type = data_type_t::NONE;
                }
                else
                {
                    m_strs[i].container = dsi;
                }
            }
        }
    }

    if (need_free)
    {
        free(ptr);
    }

    if (m_values_size != size)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Invalid DSI object! (") + std::to_string(m_values_size) + " != " + std::to_string(size) + ")")
                .c_str());
    }
    return EC_Normal;
}

OFCondition node::write(const std::string& fileName, bool write_header, bool lock_file) const
{
    FILE* f = fopen(fileName.c_str(), "wb");

    if (!f)
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Can't open file '") + fileName + "', errno=" + std::to_string(errno)).c_str());
    }

    OFCondition cond = write(f, write_header, lock_file);
    fclose(f);

    return cond;
}

OFCondition node::write(FILE* file, bool write_header, bool lock_file) const
{
    unsigned int size;
    unsigned char* buf = nullptr;
    SomiFileLocker locker;

    if (!toBuffer(buf, size))
    {
        return makeOFCondition(OFM_somibase,
            EBaseCond_DSIError,
            OF_error,
            (std::string("Failed to write ") + std::to_string(size) + " bytes to output buffer").c_str());
    }

    if (lock_file)
    {
        locker.setLock(fileno(file), true);
    }

    if (write_header)
    {
        unsigned int header[2];
        header[0] = DSI_MAGIC;
        header[1] = 1;

        if (fwrite(&header, 1, sizeof(header), file) != sizeof(header))
        {
            free(buf);
            return makeOFCondition(OFM_somibase,
                EBaseCond_DSIError,
                OF_error,
                (std::string("Failed to write ") + std::to_string(sizeof(header)) + " bytes to dsi header").c_str());
        }
    }
    size_t written = fwrite(buf, 1, size, file);
    free(buf);

    fflush(file);

    return written == size ? EC_Normal : EC_InternalError;
}

unsigned int node::getItemSize() const
{
    unsigned int size = 0;

    // item length
    size += sizeof(uint32_t);
    // number of tags
    size += sizeof(uint32_t);
    // number of strs
    size += sizeof(uint32_t);
    // reserved field
    size += sizeof(uint32_t);

    size += static_cast<unsigned int>(TAG_DISK_SIZE) * m_num_tags;
    size += static_cast<unsigned int>(STR_DISK_SIZE) * m_num_strs;

    // calculate size for tags and containers tags
    for (unsigned int i = 0; i < m_num_tags; i++)
    {
        if (!isScalar(m_tags[i]))
        {
            if (hasContainer(m_tags[i]))
            {
                size += m_tags[i].container->getItemSize();
            }
            else
            {
                size += m_tags[i].len;
            }
        }
        else
        {
            size += m_tags[i].len;
        }
    }

    // calculate size for strs and containers strs
    for (unsigned int i = 0; i < m_num_strs; i++)
    {
        if (!isScalar(m_strs[i]))
        {
            if (hasContainer(m_strs[i]))
            {
                size += m_strs[i].container->getItemSize();
            }
            else
            {
                size += m_strs[i].len;
            }
        }
        else
        {
            size += m_strs[i].len;
        }
        size += m_strs[i].name_len;
    }

    return size;
}

bool node::toBuffer(unsigned char*& buf, unsigned int& size) const
{
    unsigned int offset = 0;
    unsigned int* params;
    unsigned char* values;
    somi::dsi::tag_item* tags;
    somi::dsi::str_item* strs;

    size = getItemSize();

    buf = reinterpret_cast<unsigned char*>(malloc(size));
    if (buf == nullptr)
        return false;

    params = reinterpret_cast<unsigned int*>(buf);
    tags = reinterpret_cast<somi::dsi::tag_item*>(buf + 4 * sizeof(uint32_t));
    strs = reinterpret_cast<somi::dsi::str_item*>(reinterpret_cast<unsigned char*>(tags) + m_num_tags * TAG_DISK_SIZE);
    values = reinterpret_cast<unsigned char*>(strs) + m_num_strs * STR_DISK_SIZE;

    params[0] = size;
    params[1] = m_num_tags;
    params[2] = m_num_strs;
    params[3] = 0;

    for (unsigned int i = 0; i < m_num_tags; i++)
    {
        somi::dsi::tag_item* t = reinterpret_cast<somi::dsi::tag_item*>(reinterpret_cast<uint8_t*>(tags) + i * TAG_DISK_SIZE);
        const tag_item& tag_ = m_tags[i];

        t->config = tag_.config;
        t->name = tag_.name;
        t->offset = tag_.offset;
        t->len = tag_.len;
        t->multiplicy = tag_.multiplicy;

        if (!isScalar(tag_))
        {
            if (hasContainer(tag_))
            {
                unsigned char* subBuf;
                unsigned int subSize;

                if (!tag_.container->toBuffer(subBuf, subSize))
                {
                    free(buf);
                    return false;
                }

                memcpy(values + offset, subBuf, subSize);
                t->len = subSize;
                t->offset = offset;
                offset += subSize;
                free(subBuf);
            }
            else
            {
                memcpy(values + offset, m_values + t->offset, t->len);
                t->offset = offset;
                offset += t->len;
            }
        }
        else
        {
            unsigned int len = t->len;

            memcpy(values + offset, m_values + t->offset, len);
            t->offset = offset;

            offset += len;
        }
    }

    for (unsigned int i = 0; i < m_num_strs; i++)
    {
        somi::dsi::str_item* s = reinterpret_cast<somi::dsi::str_item*>(reinterpret_cast<uint8_t*>(strs) + i * STR_DISK_SIZE);
        const str_item& str_ = m_strs[i];

        s->config = str_.config;
        s->name_off = str_.name_off;
        s->name_len = str_.name_len;
        s->offset = str_.offset;
        s->len = str_.len;
        s->multiplicy = str_.multiplicy;

        if (!isScalar(str_))
        {
            if (hasContainer(str_))
            {
                unsigned char* subBuf;
                unsigned int subSize;

                if (!str_.container->toBuffer(subBuf, subSize))
                {
                    free(buf);
                    return false;
                }

                // copy name of str
                memcpy(values + offset, m_values + s->name_off, s->name_len);
                s->name_off = offset;
                offset += s->name_len;

                // copy value
                memcpy(values + offset, subBuf, subSize);
                s->len = subSize;
                s->offset = offset;
                offset += subSize;
                free(subBuf);
            }
            else
            {
                // copy name of str
                memcpy(values + offset, m_values + s->name_off, s->name_len);
                s->name_off = offset;
                offset += s->name_len;

                // copy value
                memcpy(values + offset, m_values + s->offset, s->len);
                s->offset = offset;
                offset += s->len;
            }
        }
        else
        {
            unsigned int len = s->len;

            // copy name of str
            memcpy(values + offset, m_values + s->name_off, s->name_len);
            s->name_off = offset;
            offset += s->name_len;

            // copy value
            memcpy(values + offset, m_values + s->offset, len);
            s->offset = offset;

            offset += len;
        }
    }

    // if ( ((unsigned int) values + offset - (unsigned int) *buf) > size ) {
    // somiVLOG_ERR("Panic! Overflow! %u > %u", ((unsigned int) values + offset - (unsigned int) *buf), size);
    // }

    return true;
}

int node::fast_find(unsigned int name, bool findInsPos) const
{
    int top, bottom, middle;
    unsigned int n;

    top = static_cast<int>(m_num_tags);
    bottom = 0;

    if (!top)
        return findInsPos ? top : -1;

    if (isArray())
    {
        // для массива name представляет собой индекс элемента
        return (name < m_num_tags) ? static_cast<int>(name) : (findInsPos ? top : -1);
    }

    while (1)
    {
        middle = (top + bottom) / 2;
        n = m_tags[middle].name;
        if (n == name)
            return middle;
        if ((bottom + 1) >= top)
            break;
        if (n < name)
            bottom = middle;
        else
            top = middle;
    }
    return findInsPos ? (n < name ? top : middle) : -1;
}

int node::fast_find(std::string_view name, bool findInsPos, bool* gotit) const
{
    int top, bottom, middle;
    int eq = 0;

    if (gotit)
        *gotit = false;

    top = static_cast<int>(m_num_strs);
    bottom = 0;

    if (!top)
        return findInsPos ? top : -1;

    while (1)
    {
        middle = (top + bottom) / 2;

        std::string_view n(reinterpret_cast<const char*>(m_values + m_strs[middle].name_off), m_strs[middle].name_len);
        eq = n.compare(name);

        if (!eq)
        {
            if (gotit)
                *gotit = true;
            return middle;
        }
        if ((bottom + 1) >= top)
            break;
        if (eq < 0)
            bottom = middle;
        else
            top = middle;
    }
    return findInsPos ? (eq < 0 ? top : middle) : -1;
}

std::string node::findString(std::string_view name, std::string_view def) const
{
    std::string res;

    if (!find(name, res, def))
        res = def;

    return res;
}

std::string node::findString(unsigned int name, std::string_view def) const
{
    std::string res;

    if (!find(name, res, def))
        res = def;

    return res;
}

bool node::matches(bool case_sensitive, std::string_view name, std::string_view value) const
{
    const somi::dsi::str_item* s = findStr(name);

    if (s == nullptr)
        return value.data() == nullptr;

    if (value.data() == nullptr)
        return false;

    if (s->config.bits.data_type != somi::dsi::data_type_t::STRING)
        // not a string
        return false;

    std::string_view s1 = get_string(s);
    if (s1.data() == nullptr)
        return false;

    if (value.length() != s1.length())
        return false;

    return case_sensitive ? strncmp(value.data(), s1.data(), value.length()) == 0
                          : strncasecmp(value.data(), s1.data(), value.length()) == 0;
}

bool node::find(std::string_view name, std::string& value, std::string_view def) const
{
    int iStr = fast_find(name, false);

    if (iStr < 0 || !m_values)
    {
        if (def.data() == nullptr)
            return false;
        value = def;
        return true;
    }

    if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        value.assign(reinterpret_cast<const char*>(m_values + m_strs[iStr].offset), m_strs[iStr].len);
        return true;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        char buf[256];

        sprintf(buf, "%d", *(reinterpret_cast<int*>(m_values + m_strs[iStr].offset)));
        value = buf;

        return true;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::INT64)
    {
        char buf[256];

#ifdef _MSC_VER
        _i64toa(*(reinterpret_cast<int64_t*>(m_values + m_strs[iStr].offset)), buf, 10);
#else
        sprintf(buf, "%" PRIi64, *(reinterpret_cast<int64_t*>(m_values + m_strs[iStr].offset)));
#endif
        value = buf;

        return true;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::UINT64)
    {
        char buf[256];

#ifdef _MSC_VER
        _ui64toa(*(reinterpret_cast<uint64_t*>(m_values + m_strs[iStr].offset)), buf, 10);
#else
        sprintf(buf, "%" PRIu64, *(reinterpret_cast<uint64_t*>(m_values + m_strs[iStr].offset)));
#endif
        value = buf;

        return true;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        char buf[256];

        sprintf(buf, "%f", *(reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + m_strs[iStr].offset))));
        value = buf;

        return true;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::BINARY)
    {
        value.assign(reinterpret_cast<const char*>(m_values + m_strs[iStr].offset), m_strs[iStr].len);
        return true;
    }
    return false;
}

bool node::getString(const somi::dsi::tag_item* item, std::string& value, int pos) const
{
    if (!item)
        return false;

    if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        if (item->len)
        {
            std::string_view value_str(reinterpret_cast<const char*>(m_values + item->offset), item->len);
            if (pos >= 0)
            {
                size_t posStart = 0;
                /* iterate over all value components */
                while (posStart < value_str.size())
                {
                    /* search for next component separator */
                    size_t pos2 = value_str.find('\\', posStart);
                    if (pos == 0)
                    {
                        if (pos2 == std::string_view::npos)
                            value.assign(value_str.substr(posStart));
                        else
                            value.assign(value_str.substr(posStart, pos2 - posStart));
                        break;
                    }
                    if (pos2 == std::string_view::npos)
                        break;

                    posStart = pos2 + 1;
                    pos--;
                }
                if (pos < 0)
                    return false;
            }
            else
            {
                value.assign(value_str);
            }
        }
        else
            value.clear();
        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

                    sprintf(buf, "%d", (reinterpret_cast<int*>(m_values + item->offset))[static_cast<size_t>(pos)]);
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

                    sprintf(buf, "%d", (reinterpret_cast<int*>(m_values + item->offset))[p]);
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[pos]);
#endif
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[p]);
#endif
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _ui64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[pos]);
#endif
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _ui64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[p]);
#endif
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

                    sprintf(buf, "%8.8f", (reinterpret_cast<double*>(m_values + item->offset))[pos]);
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

                    sprintf(buf, "%8.8f", (reinterpret_cast<double*>(m_values + item->offset))[p]);
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY)
    {
        value.clear();
        if (item->len)
        {
            value.assign(reinterpret_cast<const char*>(m_values + item->offset), item->len);
        }
        return true;
    }

    return false;
}

bool node::getStrings(const somi::dsi::tag_item* item, std::vector<std::string>& values, bool trimSpaces) const
{
    if (!item)
        return false;

    if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        if (item->len)
        {
            std::string_view value_str(reinterpret_cast<const char*>(m_values + item->offset), item->len);
            size_t posStart = 0;
            /* iterate over all value components */
            while (posStart < value_str.size())
            {
                /* search for next component separator */
                size_t pos2 = value_str.find('\\', posStart);
                std::string_view sv;
                if (pos2 == std::string_view::npos)
                    sv = value_str.substr(posStart);
                else
                    sv = value_str.substr(posStart, pos2 - posStart);
                if (trimSpaces)
                {
                    values.emplace_back(somi::strutil::trim_sv(sv));
                }
                else
                {
                    values.emplace_back(sv);
                }

                if (pos2 == std::string_view::npos)
                    break;

                posStart = pos2 + 1;
            }
        }
        else
            values.clear();
        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        if (item->len)
        {
            char buf[256];

            for (unsigned int i = 0; i < item->multiplicy; i++)
            {
                sprintf(buf, "%d", (reinterpret_cast<int*>(m_values + item->offset))[i]);
                values.push_back(buf);
            }
        }
        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
    {
        if (item->len)
        {
            char buf[256];

            for (unsigned int i = 0; i < item->multiplicy; i++)
            {
#ifdef _MSC_VER
                _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[i], buf, 10);
#else
                sprintf(buf, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[i]);
#endif
                values.push_back(buf);
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
    {
        if (item->len)
        {
            char buf[256];

            for (unsigned int i = 0; i < item->multiplicy; i++)
            {
#ifdef _MSC_VER
                _ui64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[i], buf, 10);
#else
                sprintf(buf, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[i]);
#endif
                values.push_back(buf);
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        if (item->len)
        {
            char buf[256];

            for (unsigned int i = 0; i < item->multiplicy; i++)
            {
                sprintf(buf, "%8.8f", (reinterpret_cast<double*>(m_values + item->offset))[i]);
                values.push_back(buf);
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY)
    {
        if (item->len)
        {
            values.push_back(std::string(reinterpret_cast<const char*>(m_values + item->offset), item->len));
        }
        return true;
    }
    return false;
}

bool node::getStringsv(const somi::dsi::tag_item* item, std::vector<std::string_view>& values) const
{
    if (!item)
        return false;

    if (item->config.bits.data_type != somi::dsi::data_type_t::STRING)
        return false;

    if (item->len)
    {
        std::string_view value_str(reinterpret_cast<const char*>(m_values + item->offset), item->len);
        size_t posStart = 0;
        /* iterate over all value components */
        while (posStart < value_str.size())
        {
            /* search for next component separator */
            size_t pos2 = value_str.find('\\', posStart);
            std::string_view sv;
            if (pos2 == std::string_view::npos)
                sv = value_str.substr(posStart);
            else
                sv = value_str.substr(posStart, pos2 - posStart);

            values.emplace_back(sv);

            if (pos2 == std::string_view::npos)
                break;

            posStart = pos2 + 1;
        }
    }
    else
        values.clear();
    return true;
}

bool node::getString(const somi::dsi::str_item* item, std::string& value, int pos) const
{
    if (!item)
        return false;

    if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        if (item->len)
        {
            std::string_view value_str(reinterpret_cast<const char*>(m_values + item->offset), item->len);
            if (pos >= 0)
            {
                size_t posStart = 0;
                /* iterate over all value components */
                while (posStart < value_str.size())
                {
                    /* search for next component separator */
                    size_t pos2 = value_str.find('\\', posStart);
                    if (pos == 0)
                    {
                        if (pos2 == std::string_view::npos)
                            value.assign(value_str.substr(posStart));
                        else
                            value.assign(value_str.substr(posStart, pos2 - posStart));
                        break;
                    }
                    if (pos2 == std::string_view::npos)
                        break;

                    posStart = pos2 + 1;
                    pos--;
                }
                if (pos < 0)
                    return false;
            }
            else
            {
                value.assign(value_str);
            }
        }
        else
            value.clear();
        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

                    sprintf(buf, "%d", (reinterpret_cast<int*>(m_values + item->offset))[static_cast<size_t>(pos)]);
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

                    sprintf(buf, "%d", (reinterpret_cast<int*>(m_values + item->offset))[p]);
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[pos]);
#endif
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[p], buf, 10);
#else
                    sprintf(buf, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[p]);
#endif
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _ui64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[pos], buf, 10);
#else
                    sprintf(buf, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[pos]);
#endif
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

#ifdef _MSC_VER
                    _i64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[p], buf, 10);
#else
                    sprintf(buf, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[p]);
#endif
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        value.clear();

        if (item->len)
        {
            if (pos >= 0)
            {
                if (static_cast<size_t>(pos) < item->multiplicy)
                {
                    char buf[256];

                    sprintf(buf, "%8.8f", (reinterpret_cast<double*>(m_values + item->offset))[pos]);
                    value = buf;
                }
            }
            else
            {
                for (size_t p = 0; p < item->multiplicy; p++)
                {
                    char buf[256];

                    sprintf(buf, "%8.8f", (reinterpret_cast<double*>(m_values + item->offset))[p]);
                    if (p)
                        value += '\\';
                    value += buf;
                }
            }
        }

        return true;
    }
    return false;
}

bool node::find(unsigned int name, std::string& value, std::string_view def) const
{
    int pos = fast_find(name);

    if (pos < 0 || !m_values)
    {
        if (def.data() == nullptr)
            return false;
        value = def;
        return true;
    }

    return node::getString(&m_tags[pos], value);
}

bool node::findis(std::string_view name, int& value, int def) const
{
    value = def;

    int iStr = fast_find(name, false);

    if (iStr < 0 || !m_values)
        return false;

    if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        std::string_view sv(reinterpret_cast<const char*>(m_values + m_strs[iStr].offset), m_strs[iStr].len);
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
        if (ec != std::errc())
            return false;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        value = *(reinterpret_cast<int*>(m_values + m_strs[iStr].offset));
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        value = static_cast<int>(
            *(reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + m_strs[iStr].offset))));
    }
    else
        return false;

    return true;
}

int node::findi(std::string_view name, int def) const
{
    int value;

    if (!findis(name, value, def))
        return def;

    return value;
}

bool node::findis(unsigned int name, int& value, int def) const
{
    value = def;

    int pos = fast_find(name);

    if (pos < 0 || !m_values)
        return false;

    if (m_tags[pos].len == 0)
        return false;

    if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        std::string_view sv(reinterpret_cast<const char*>(m_values + m_tags[pos].offset), m_tags[pos].len);
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
        if (ec != std::errc())
            return false;
    }
    else if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        value = *(reinterpret_cast<int*>(m_values + m_tags[pos].offset));
    }
    else if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        value = static_cast<int>(
            *(reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + m_tags[pos].offset))));
    }
    else
        return false;

    return true;
}

int node::findi(unsigned int name, int def) const
{
    int value;

    if (!findis(name, value, def))
        return def;

    return value;
}

double node::findd(std::string_view name, double def) const
{
    int iStr = fast_find(name);

    if (iStr < 0 || !m_values)
        return def;

    if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        double value;
        std::string_view sv(reinterpret_cast<const char*>(m_values + m_strs[iStr].offset), m_strs[iStr].len);
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
        if (ec != std::errc())
            return def;
        return value;
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        return static_cast<double>(*(reinterpret_cast<int*>(m_values + m_strs[iStr].offset)));
    }
    else if (m_strs[iStr].config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        return *(reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + m_strs[iStr].offset)));
    }
    return def;
}

double node::findd(unsigned int name, double def) const
{
    int pos = fast_find(name);

    if (pos < 0 || !m_values)
        return def;

    if (m_tags[pos].len == 0)
        return def;

    if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::STRING)
    {
        double value;
        std::string_view sv(reinterpret_cast<const char*>(m_values + m_tags[pos].offset), m_tags[pos].len);
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
        if (ec != std::errc())
            return def;
        return value;
    }
    else if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::INTEGER)
    {
        return static_cast<double>(*(reinterpret_cast<int*>(m_values + m_tags[pos].offset)));
    }
    else if (m_tags[pos].config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
    {
        return *(reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + m_tags[pos].offset)));
    }
    return def;
}

int64_t node::findi64(std::string_view name, int64_t def) const
{
    int pos = fast_find(name, false);

    if (pos < 0 || !m_values)
        return def;

    return get_value(&m_strs[pos], 0, def);
}

int64_t node::findi64(unsigned int name, int64_t def) const
{
    int pos = fast_find(name);

    if (pos < 0 || !m_values)
        return def;

    return get_value(&m_tags[pos], 0, def);
}

uint64_t node::findu64(std::string_view name, uint64_t def) const
{
    int pos = fast_find(name, false);

    if (pos < 0 || !m_values)
        return def;

    return get_value(&m_strs[pos], 0, def);
}

uint64_t node::findu64(unsigned int name, uint64_t def) const
{
    int pos = fast_find(name, false);

    if (pos < 0 || !m_values)
        return def;

    return get_value(&m_strs[pos], 0, def);
}

bool node::want_add_value(unsigned int size, unsigned int& offset)
{
    unsigned int values_occupied_bytes = m_values_size;
    unsigned int values_need_bytes = values_occupied_bytes + size;
    bool need_realloc = false;

    if (values_need_bytes > m_values_buf_size)
    {
        // values_need_bytes = values_need_bytes+(values_need_bytes-m_values_buf_size);

        unsigned int round_buf_padd = values_need_bytes / 2;
        round_buf_padd = round_buf_padd > 2048 ? 2048 : round_buf_padd;
        values_need_bytes = (values_need_bytes + round_buf_padd + 15) & ~static_cast<unsigned int>(0xF);

        need_realloc = true;
    }

    if (!m_free_values)
    {
        // tags still at read/only area, we need to copy all tags to new buf
        unsigned char* values = reinterpret_cast<unsigned char*>(malloc(values_need_bytes));
        if (values == nullptr)
            return false;
        if (m_values)
            memcpy(values, m_values, values_occupied_bytes);
        //		somiVLOG_DEBUG("REALLOC SCALARS %08x -> %08x:%d", m_values, values, values_need_bytes);
        m_values = values;
        m_free_values = true;
        need_realloc = false;
        m_values_buf_size = values_need_bytes;
    }

    if (need_realloc)
    {
        //		somiVLOG_DEBUG("REALLOC SCALARS %08x -> %08x:%d", m_values, values, values_need_bytes);
        if (m_values)
        {
            m_values = reinterpret_cast<unsigned char*>(realloc(m_values, values_need_bytes));
        }
        else
        {
            m_values = reinterpret_cast<unsigned char*>(malloc(values_need_bytes));
        }
        if (m_values == nullptr)
            return false;
        m_values_buf_size = values_need_bytes;
    }

    offset = m_values_size;

    return true;
}

bool node::want_add_tag()
{
    unsigned int tags_occupied_bytes = m_num_tags * sizeof(somi::dsi::tag_item);
    unsigned int tags_need_bytes = tags_occupied_bytes + sizeof(somi::dsi::tag_item);
    bool need_realloc = false;

    if (tags_need_bytes > m_tags_size)
    {
        unsigned int round_buf_padd = tags_need_bytes / 2;
        round_buf_padd = round_buf_padd > 256 ? 256 : round_buf_padd;
        tags_need_bytes = (tags_need_bytes + round_buf_padd + 15) & ~static_cast<unsigned int>(0xF);
        need_realloc = true;
    }

    if (!m_free_tags)
    {
        // tags still at read/only area, we need to copy all tags to new buf
        somi::dsi::tag_item* tags = reinterpret_cast<somi::dsi::tag_item*>(malloc(tags_need_bytes));
        if (tags == nullptr)
            return false;
        if (m_tags)
            memcpy(tags, m_tags, tags_occupied_bytes);
        m_tags = tags;
        m_free_tags = true;
        need_realloc = false;
        m_tags_size = tags_need_bytes;
    }

    if (m_tags)
    {
        if (need_realloc)
        {
            m_tags = reinterpret_cast<somi::dsi::tag_item*>(realloc(m_tags, tags_need_bytes));
            if (m_tags == nullptr)
                return false;
            m_tags_size = tags_need_bytes;
        }
    }
    else
    {
        m_tags = reinterpret_cast<somi::dsi::tag_item*>(malloc(tags_need_bytes));
        if (m_tags == nullptr)
            return false;
        m_tags_size = tags_need_bytes;
    }

    return true;
}

bool node::want_add_str()
{
    unsigned int strs_occupied_bytes = m_num_strs * sizeof(somi::dsi::str_item);
    unsigned int strs_need_bytes = strs_occupied_bytes + sizeof(somi::dsi::str_item);
    bool need_realloc = false;

    if (strs_need_bytes > m_strs_size)
    {
        unsigned int round_buf_padd = strs_need_bytes / 2;
        round_buf_padd = round_buf_padd > 256 ? 256 : round_buf_padd;
        strs_need_bytes = (strs_need_bytes + round_buf_padd + 15) & ~static_cast<unsigned int>(0xF);
        need_realloc = true;
    }

    if (!m_free_strs)
    {
        // strs still at read/only area, we need to copy all strs to new buf
        somi::dsi::str_item* strs = reinterpret_cast<somi::dsi::str_item*>(malloc(strs_need_bytes));
        if (strs == nullptr)
            return false;
        if (m_strs)
            memcpy(strs, m_strs, strs_occupied_bytes);
        m_strs = strs;
        m_free_strs = true;
        need_realloc = false;
        m_strs_size = strs_need_bytes;
    }

    if (need_realloc)
    {
        m_strs = reinterpret_cast<somi::dsi::str_item*>(realloc(m_strs, strs_need_bytes));
        if (m_strs == nullptr)
            return false;
        m_strs_size = strs_need_bytes;
    }

    return true;
}

#ifndef _DSI_NO_DCMTK_
OFCondition node::addDcmElement(DcmElement& elem, const std::function<bool(const DcmTag&)>& filter)
{
    char* c;

    // skip only group lengths ?
    if (elem.getETag() != 0)
    {
        unsigned int name = (static_cast<unsigned int>(elem.getGTag()) << 16) | elem.getETag();
        size_t elem_len = elem.getLength();
        DcmEVR ident = elem.ident();

        // автоматически добавляем имя создателя приватной группы СОМИ
        if (ident == EVR_UNKNOWN || ident == EVR_UN)
        {
            if (elem.getGTag() == 0x7D73)
            {
                DcmTag etag(elem.getGTag(), elem.getETag(), (elem.getETag() < 0x1000) ? nullptr : "NS SOMI");
                ident = etag.getEVR();
            }
        }

        switch (ident)
        {
            // data:
            case EVR_PixelData:
                addb(name, nullptr, 0, DcmEVRToDsi(ident));
                break;
            case EVR_OverlayData:
                addb(name, nullptr, 0, DcmEVRToDsi(ident));
                break;
            // strings
            case EVR_AE:
            case EVR_AS:
            case EVR_CS:
            case EVR_DA:
            case EVR_DS:
            case EVR_DT:
            case EVR_IS:
            case EVR_TM:
            case EVR_UI:
            case EVR_UR:
                if (elem_len > 0)
                {
                    OFstatic_cast(DcmByteString*, &elem)->getString(c);
                    unsigned int len = OFstatic_cast(DcmByteString*, &elem)->getRealLength();
                    add(name, std::string_view(c, len), static_cast<unsigned int>(elem.getVM()), DcmEVRToDsi(ident));
                }
                else
                {
                    add(name, std::string_view(), 1, DcmEVRToDsi(ident));
                }
                break;
            case EVR_LO:
            case EVR_LT:
            case EVR_PN:
            case EVR_SH:
            case EVR_ST:
            case EVR_UT:
                if (elem_len > 0)
                {
                    OFstatic_cast(DcmCharString*, &elem)->getString(c);
                    unsigned int len = OFstatic_cast(DcmCharString*, &elem)->getRealLength();
                    add(name, std::string_view(c, len), static_cast<unsigned int>(elem.getVM()), DcmEVRToDsi(ident));
                }
                else
                {
                    add(name, std::string_view(), 1, DcmEVRToDsi(ident));
                }
                break;
            // doubles
            case EVR_FL:
            case EVR_OF:
                if (elem_len > 0)
                {
                    DcmFloatingPointSingle* el = reinterpret_cast<DcmFloatingPointSingle*>(&elem);
                    Float32* ptr;
                    if (el->getFloat32Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<double> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = static_cast<double>(ptr[i]);
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<double*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_FD:
                if (elem_len > 0)
                {
                    DcmFloatingPointDouble* el = reinterpret_cast<DcmFloatingPointDouble*>(&elem);
                    Float64* ptr;
                    if (el->getFloat64Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<double> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<double*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            // integers
            case EVR_UL:
                if (elem_len > 0)
                {
                    DcmUnsignedLong* el = reinterpret_cast<DcmUnsignedLong*>(&elem);
                    Uint32* ptr;
                    if (el->getUint32Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<int> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = static_cast<int>(ptr[i]);
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<int*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_SL:
                if (elem_len > 0)
                {
                    DcmSignedLong* el = reinterpret_cast<DcmSignedLong*>(&elem);
                    Sint32* ptr;
                    if (el->getSint32Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<int> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<int*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_SS:
                if (elem_len > 0)
                {
                    DcmSignedShort* el = reinterpret_cast<DcmSignedShort*>(&elem);
                    Sint16* ptr;
                    if (el->getSint16Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<int> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<int*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_US:
                if (elem_len > 0)
                {
                    DcmUnsignedShort* el = reinterpret_cast<DcmUnsignedShort*>(&elem);
                    Uint16* ptr;
                    if (el->getUint16Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<int> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<int*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_SV:
                if (elem_len > 0)
                {
                    DcmSigned64bitVeryLong* el = reinterpret_cast<DcmSigned64bitVeryLong*>(&elem);
                    Sint64* ptr;
                    if (el->getSint64Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<int64_t> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<int64_t*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            case EVR_UV:
                if (elem_len > 0)
                {
                    DcmUnsigned64bitVeryLong* el = reinterpret_cast<DcmUnsigned64bitVeryLong*>(&elem);
                    Uint64* ptr;
                    if (el->getUint64Array(ptr).good())
                    {
                        size_t vm = el->getVM();
                        std::vector<uint64_t> values(vm);
                        for (size_t i = 0; i < vm; i++)
                        {
                            values[i] = ptr[i];
                        }
                        add(name, values.data(), static_cast<unsigned int>(vm), DcmEVRToDsi(ident));
                    }
                }
                else
                {
                    add(name, static_cast<uint64_t*>(nullptr), 0, DcmEVRToDsi(ident));
                }
                break;
            // sequence
            case EVR_SQ:
            {
#ifndef _DSI_TEST_ENVIRONMENT_

                bool bSkip = false;

                if (filter != nullptr)
                {
                    bSkip = !filter(elem.getTag());
                }

                if (bSkip)
                {
                    // somiVLOG_DEBUG( "Ignore sequence [%04x,%04x], %lld bytes", elem.getGTag(), elem.getETag(), (long long
                    // int) elem.getLength());
                }
                else
#endif
                {
                    node* dsi = setArray(name, false);
                    if (!dsi)
                        return EC_MemoryExhausted;

                    return dsi->createFromSeq(OFstatic_cast(DcmSequenceOfItems*, &elem));
                }
            }
            break;

            default:
                break;
        }
    }
    return EC_Normal;
}
#endif

bool node::addTag(
    unsigned int name, tag_item_flags_t config, const void* value, unsigned int value_len, unsigned int multiplicy)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    somi::dsi::tag_item* item = nullptr;
    unsigned int offset;

    // ищем положение новыго тэга (работает как для Map так и для Array)
    int pos_ = fast_find(name, true);
    if (pos_ < 0)
        return false;
    unsigned int pos = static_cast<unsigned int>(pos_);

    item = &m_tags[pos];

    if (pos < m_num_tags && name == item->name)
    {
        // reuse the tag item
        if (hasContainer(item))
        {
            // we replace container, lets destroy it first
            delete item->container;
            item->container = nullptr;
        }
        // lets try to reuse value buffer
        if (isScalar(*item) && (value_len <= item->len))
        {
            // reuse old buffer!
            offset = item->offset;
        }
        else
        {
            if (!want_add_value(value_len, offset))
                return false;
            m_values_size += value_len;
        }
    }
    else
    {
        if (!want_add_value(value_len, offset))
            return false;

        if (!want_add_tag())
            return false;

        item = &m_tags[pos];

        for (unsigned int i = m_num_tags; i > pos; i--)
        {
            m_tags[i] = m_tags[i - 1];
        }
        m_num_tags++;
        m_values_size += value_len;
    }

    item->config = config;
    // для массива мы не храним имени тэга
    item->name = isMap() ? name : 0;
    item->multiplicy = multiplicy;
    item->offset = offset;
    item->container = nullptr;
    if (value)
    {
        item->len = value_len;
        memcpy((m_values + offset), value, value_len);
    }
    else
    {
        item->len = 0;
        memset((m_values + offset), 0, value_len);
    }

    return true;
}

bool node::addStr(std::string_view name, str_item_flags_t config, const void* value, unsigned int value_len)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    somi::dsi::str_item* item = nullptr;
    unsigned int offset;

    bool gotit = false;

    int pos_ = fast_find(name, true, &gotit);
    if (pos_ < 0)
        return false;

    unsigned int pos = static_cast<unsigned int>(pos_);
    unsigned int name_len_ = static_cast<unsigned int>(name.length());

    item = &m_strs[pos];

    if (pos < m_num_strs && gotit)
    {
        // reuse the str item
        if (hasContainer(item))
        {
            // we replace container, lets destroy it first
            delete item->container;
            item->container = nullptr;
        }

        // lets try to reuse value buffer
        if (isScalar(*item) && (value_len <= item->len))
        {
            // reuse old buffer!
            offset = item->offset;
        }
        else
        {
            if (!want_add_value(value_len + name_len_, offset))
                return false;
            item->name_len = name_len_;
            item->name_off = offset;
            memcpy((m_values + offset), name.data(), name_len_);
            offset = offset + name_len_;
            m_values_size += name_len_ + value_len;
        }
    }
    else
    {
        if (!want_add_value(value_len + name_len_, offset))
            return false;

        // shift strs items
        if (!want_add_str())
            return false;

        item = &m_strs[pos];

        for (unsigned int i = m_num_strs; i > pos; i--)
        {
            m_strs[i] = m_strs[i - 1];
        }
        m_num_strs++;

        item->name_len = name_len_;
        item->name_off = offset;
        memcpy((m_values + offset), name.data(), name_len_);
        offset = offset + name_len_;
        m_values_size += name_len_ + value_len;
    }

    item->config = config;
    item->len = value_len;
    item->multiplicy = 1;
    item->offset = offset;
    item->container = nullptr;

    if (value != nullptr)
        memcpy(m_values + offset, value, value_len);
    else
        memset(m_values + offset, 0, value_len);

    return true;
}

bool node::remove(unsigned int name)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    int pos = fast_find(name);

    if (pos < 0)
        return false;

    if (hasContainer(m_tags[pos]))
    {
        delete m_tags[pos].container;
        m_tags[pos].container = nullptr;
    }

    for (unsigned int i = static_cast<unsigned int>(pos) + 1; i < m_num_tags; i++)
    {
        m_tags[i - 1] = m_tags[i];
    }
    m_num_tags--;

    return true;
}

bool node::remove_tag(unsigned int pos)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    if (pos >= m_num_tags)
        return false;

    if (hasContainer(m_tags[pos]))
    {
        delete m_tags[pos].container;
        m_tags[pos].container = nullptr;
    }

    for (unsigned int i = pos + 1; i < m_num_tags; i++)
    {
        m_tags[i - 1] = m_tags[i];
    }
    m_num_tags--;

    return true;
}

bool node::remove_tag(const std::list<unsigned int>& pos)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    for (unsigned int p : pos)
    {
        if (p < m_num_tags)
        {
            // помечаем узел для удаления
            m_tags[p].config.bits.mark = true;
        }
    }

    // удаляем все отмеченные, копируем все неотмечененные
    unsigned int j = 0;
    for (unsigned int i = 0; i < m_num_tags; ++i)
    {
        if (m_tags[i].config.bits.mark)
        {
            if (hasContainer(m_tags[i]))
            {
                delete m_tags[i].container;
                m_tags[i].container = nullptr;
            }
        }
        else
        {
            m_tags[j++] = m_tags[i];
        }
    }
    m_num_tags = j;
    return true;
}

bool node::remove(std::string_view name)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    int pos = fast_find(name, false);
    if (pos < 0)
        return false;

    if (hasContainer(m_strs[pos]))
    {
        delete m_strs[pos].container;
        m_strs[pos].container = nullptr;
    }

    for (unsigned int i = static_cast<unsigned int>(pos) + 1; i < m_num_strs; i++)
    {
        m_strs[i - 1] = m_strs[i];
    }
    m_num_strs--;

    return true;
}

bool node::move(unsigned int src_name, unsigned int dst_name)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    if (src_name == dst_name)
        return true;

    remove(dst_name);

    int pos = fast_find(src_name);

    if (pos < 0)
        return false;

    somi::dsi::tag_item tag = m_tags[pos];

    for (unsigned int i = static_cast<unsigned int>(pos) + 1; i < m_num_tags; i++)
    {
        m_tags[i - 1] = m_tags[i];
    }

    m_num_tags--;

    pos = fast_find(dst_name, true);

    for (int i = static_cast<int>(m_num_tags) - 1; i >= pos; i--)
    {
        m_tags[i + 1] = m_tags[i];
    }

    tag.name = dst_name;

    m_tags[pos] = tag;

    m_num_tags++;

    return true;
}

bool node::move(std::string_view src_name, std::string_view dst_name)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return false;

    if (src_name == dst_name)
        return true;

    remove(dst_name);

    int pos = fast_find(src_name, false);
    if (pos < 0)
        return false;

    somi::dsi::str_item str = m_strs[pos];

    for (unsigned int i = static_cast<unsigned int>(pos) + 1; i < m_num_strs; i++)
    {
        m_strs[i - 1] = m_strs[i];
    }

    m_num_strs--;

    unsigned int offset;
    unsigned int name_len = static_cast<unsigned int>(dst_name.length());
    pos = fast_find(dst_name, true);

    if (str.name_len >= name_len)
    {
        offset = str.name_off;
    }
    else
    {
        if (!want_add_value(name_len, offset))
            return false;

        m_values_size += name_len;
    }

    // shift tags items
    for (int i = static_cast<int>(m_num_strs) - 1; i >= pos; i--)
    {
        m_strs[i + 1] = m_strs[i];
    }
    m_num_strs++;

    str.name_len = name_len;
    str.name_off = offset;

    memcpy((m_values + offset), dst_name.data(), static_cast<size_t>(name_len));

    m_strs[pos] = str;

    return true;
}

bool node::add(unsigned int name, std::string_view value, unsigned int multiplicy, DsiEVR dsi_vr)
{
    return addTag(
        name, { somi::dsi::data_type_t::STRING, dsi_vr }, value.data(), static_cast<unsigned int>(value.length()), multiplicy);
}

bool node::add(std::string_view name, std::string_view value)
{
    return addStr(name, somi::dsi::data_type_t::STRING, value.data(), static_cast<unsigned int>(value.length()));
}

bool node::add(unsigned int name, int value, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::INTEGER, dsi_vr }, reinterpret_cast<void*>(&value), sizeof(value), 1);
}

bool node::add(std::string_view name, int value)
{
    return addStr(name, somi::dsi::data_type_t::INTEGER, reinterpret_cast<void*>(&value), sizeof(value));
}

bool node::add(unsigned int name, double value, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::DOUBLE, dsi_vr }, reinterpret_cast<void*>(&value), sizeof(value), 1);
}

bool node::addb(unsigned int name, const void* value, unsigned int len, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::BINARY, dsi_vr }, const_cast<void*>(value), len, 1);
}

bool node::add(std::string_view name, double value)
{
    return addStr(name, somi::dsi::data_type_t::DOUBLE, reinterpret_cast<void*>(&value), sizeof(value));
}

bool node::add(unsigned int name, const int* values, unsigned int multiplicy, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::INTEGER, dsi_vr }, values, sizeof(int) * multiplicy, multiplicy);
}

bool node::add(unsigned int name, const double* values, unsigned int multiplicy, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::DOUBLE, dsi_vr }, values, sizeof(double) * multiplicy, multiplicy);
}

bool node::add(unsigned int name, const int64_t* values, unsigned int multiplicy, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::INT64, dsi_vr }, values, sizeof(int64_t) * multiplicy, multiplicy);
}

bool node::add(unsigned int name, const uint64_t* values, unsigned int multiplicy, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::UINT64, dsi_vr }, values, sizeof(uint64_t) * multiplicy, multiplicy);
}

bool node::add64(std::string_view name, int64_t value)
{
    return addStr(name, somi::dsi::data_type_t::INT64, reinterpret_cast<void*>(&value), sizeof(value));
}

bool node::add64(std::string_view name, uint64_t value)
{
    return addStr(name, somi::dsi::data_type_t::UINT64, reinterpret_cast<void*>(&value), sizeof(value));
}

bool node::add64(unsigned int name, int64_t value, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::INT64, dsi_vr }, reinterpret_cast<void*>(&value), sizeof(value), 1);
}

bool node::add64(unsigned int name, uint64_t value, DsiEVR dsi_vr)
{
    return addTag(name, { somi::dsi::data_type_t::UINT64, dsi_vr }, reinterpret_cast<void*>(&value), sizeof(value), 1);
}

node* node::setArray(unsigned int name, bool createItem, unsigned int tag_buf_size, unsigned int val_buf_size)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return nullptr;

    somi::dsi::tag_item* item = nullptr;

    unsigned int pos;
    // запрашиваем точку для вставки/установки
    int pos_ = fast_find(name, true);
    if (pos_ < 0)
        return nullptr;
    pos = static_cast<unsigned int>(pos_);

    item = &m_tags[pos];
    if (pos < m_num_tags && (isArray() || name == item->name))
    {
        // замена существующего элемента MAP или Array
        // reuse tag item
        if (hasContainer(item))
        {
            delete item->container;
            item->container = nullptr;
        }
    }
    else
    {
        // вставка в позицию ключа Map или в конец Array
        // shift tags items
        if (!want_add_tag())
            return nullptr;

        item = &m_tags[pos];

        for (unsigned int i = m_num_tags; i > pos; i--)
        {
            m_tags[i] = m_tags[i - 1];
        }
        m_num_tags++;
    }

    node* ptr = new node(item_type_t::ARRAY);
    if (!ptr)
    {
        // somiVLOG_ERR("Cant allocate tag container [%d]", name);
        return nullptr;
    }
    if (createItem && !ptr->create(tag_buf_size, 0, val_buf_size))
    {
        // somiVLOG_ERR("Cant create tag container [%d]", name);
        delete ptr;
        return nullptr;
    }
#ifndef _DSI_NO_DCMTK_
    item->config = { somi::dsi::item_type_t::ARRAY, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#else
    item->config = { somi::dsi::item_type_t::ARRAY, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#endif
    item->name = isMap() ? name : 0;
    item->len = 0;
    item->multiplicy = 1;
    item->offset = 0;
    item->container = ptr;

    return ptr;
}

node* node::insertArray(unsigned int name, bool createItem, unsigned int tag_buf_size, unsigned int val_buf_size)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return nullptr;

    somi::dsi::tag_item* item = nullptr;

    unsigned int pos;
    // ищем точку вставки или замены
    int pos_ = fast_find(name, true);
    if (pos_ < 0)
        return nullptr;
    pos = static_cast<unsigned int>(pos_);

    item = &m_tags[pos];
    if (pos < m_num_tags && (isMap() && name == item->name))
    {
        // замена возможна только если мы MAP
        // reuse tag item
        if (hasContainer(item))
        {
            delete item->container;
            item->container = nullptr;
        }
    }
    else
    {
        // shift tags items
        if (!want_add_tag())
            return nullptr;

        item = &m_tags[pos];

        for (unsigned int i = m_num_tags; i > pos; i--)
        {
            m_tags[i] = m_tags[i - 1];
        }
        m_num_tags++;
    }

    node* ptr = new node(item_type_t::ARRAY);
    if (!ptr)
    {
        // somiVLOG_ERR("Cant allocate tag container [%d]", name);
        return nullptr;
    }
    if (createItem && !ptr->create(tag_buf_size, 0, val_buf_size))
    {
        // somiVLOG_ERR("Cant create tag container [%d]", name);
        delete ptr;
        return nullptr;
    }
#ifndef _DSI_NO_DCMTK_
    item->config = { somi::dsi::item_type_t::ARRAY, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#else
    item->config = { somi::dsi::item_type_t::ARRAY, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#endif
    item->name = isMap() ? name : 0;
    item->len = 0;
    item->multiplicy = 1;
    item->offset = 0;
    item->container = ptr;

    return ptr;
}

node* node::setMap(
    unsigned int name, bool createItem, unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return nullptr;

    somi::dsi::tag_item* item = nullptr;

    // запрашиваем точку для вставки/установки
    int pos_ = fast_find(name, true);
    if (pos_ < 0)
        return nullptr;
    unsigned int pos = static_cast<unsigned int>(pos_);

    item = &m_tags[pos];
    if (pos < m_num_tags && (isArray() || name == item->name))
    {
        // замена значения по ключу MAP или по индексу ARRAY
        // reuse tag item
        if (hasContainer(item))
        {
            delete item->container;
            item->container = nullptr;
        }
    }
    else
    {
        // вставка в позицию ключа Map или в конец Array
        // shift tags items
        if (!want_add_tag())
            return nullptr;

        item = &m_tags[pos];

        for (unsigned int i = m_num_tags; i > pos; i--)
        {
            m_tags[i] = m_tags[i - 1];
        }
        m_num_tags++;
    }

    node* ptr = new node(item_type_t::MAP);
    if (!ptr)
    {
        // somiVLOG_ERR("Cant allocate tag container [%d]", name);
        return nullptr;
    }
    if (createItem && !ptr->create(tag_buf_size, str_buf_size, val_buf_size))
    {
        // somiVLOG_ERR("Cant create tag container [%d]", name);
        delete ptr;
        return nullptr;
    }
#ifndef _DSI_NO_DCMTK_
    item->config = { somi::dsi::item_type_t::MAP, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#else
    item->config = { somi::dsi::item_type_t::MAP, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#endif
    item->name = isMap() ? name : 0;
    item->len = 0;
    item->multiplicy = 1;
    item->offset = 0;
    item->container = ptr;

    return ptr;
}

node* node::insertMap(
    unsigned int name, bool createItem, unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return nullptr;

    somi::dsi::tag_item* item = nullptr;

    // ищем позицию для добавления (работает как для Map так и для Array)
    int pos_ = fast_find(name, true);
    if (pos_ < 0)
        return nullptr;
    unsigned int pos = static_cast<unsigned int>(pos_);

    item = &m_tags[pos];
    if (pos < m_num_tags && (isMap() && name == item->name))
    {
        // reuse tag item
        if (hasContainer(item))
        {
            delete item->container;
            item->container = nullptr;
        }
    }
    else
    {
        // shift tags items
        if (!want_add_tag())
            return nullptr;

        item = &m_tags[pos];

        for (unsigned int i = m_num_tags; i > pos; i--)
        {
            m_tags[i] = m_tags[i - 1];
        }
        m_num_tags++;
    }

    node* ptr = new node(item_type_t::MAP);
    if (!ptr)
    {
        // somiVLOG_ERR("Cant allocate tag container [%d]", name);
        return nullptr;
    }
    if (createItem && !ptr->create(tag_buf_size, str_buf_size, val_buf_size))
    {
        // somiVLOG_ERR("Cant create tag container [%d]", name);
        delete ptr;
        return nullptr;
    }
#ifndef _DSI_NO_DCMTK_
    item->config = { somi::dsi::item_type_t::MAP, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#else
    item->config = { somi::dsi::item_type_t::MAP, somi::dsi::data_type_t::NONE, DSI_EVR_SQ };
#endif
    item->name = isMap() ? name : 0;
    item->len = 0;
    item->multiplicy = 1;
    item->offset = 0;
    item->container = ptr;

    return ptr;
}

node* node::setMap(
    std::string_view name, bool createItem, unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    // modification of attached object is not allowed
    if (m_is_attached)
        return nullptr;

    somi::dsi::str_item* item;

    const unsigned int name_len = static_cast<unsigned int>(name.length());

    bool gotit = false;
    int pos = fast_find(name, true, &gotit);

    if (pos < 0)
        return nullptr;

    item = &m_strs[pos];

    if (pos < static_cast<int>(m_num_strs) && gotit)
    {
        // reuse the str item
        if (hasContainer(item))
        {
            delete item->container;
            item->container = nullptr;
        }
    }
    else
    {
        unsigned int offset;
        if (!want_add_value(name_len, offset))
            return nullptr;

        // shift tags items
        if (!want_add_str())
            return nullptr;

        item = &m_strs[pos];

        for (unsigned int i = m_num_strs; i > static_cast<unsigned int>(pos); i--)
        {
            m_strs[i] = m_strs[i - 1];
        }
        m_num_strs++;

        item->name_len = name_len;
        item->name_off = offset;
        memcpy((m_values + offset), name.data(), name_len);

        m_values_size += name_len;
    }

    node* ptr = new node(item_type_t::MAP);
    if (!ptr)
    {
        // somiVLOG_ERR("Cant allocate str container [%s]", name);
        return nullptr;
    }
    if (createItem && !ptr->create(tag_buf_size, str_buf_size, val_buf_size))
    {
        // somiVLOG_ERR("Cant create str container [%s]", name);
        delete ptr;
        return nullptr;
    }

    item->config = { somi::dsi::item_type_t::MAP, somi::dsi::data_type_t::NONE };
    item->len = 0;
    item->multiplicy = 1;
    item->offset = 0;
    item->container = ptr;

    return ptr;
}

#ifndef _DSI_NO_DCMTK_
const char* node::checkPrivateReservationTag(const DcmTagKey& name)
{
    Uint16 group = name.getGroup();

    if (group % 2)
    {
        Uint16 element = name.getElement();
        if (group == 0x7D73)
        {
            static const char* _dsi_somi_creator = "NS SOMI";
            if (element >= 0x1000)
            {
                unsigned int ptag = (static_cast<unsigned int>(group) << 16) | (element >> 8);
                if (!findTag(ptag))
                {
                    add(ptag, _dsi_somi_creator);
                }
            }
            return _dsi_somi_creator;
        }
    }

    return nullptr;
}

bool node::add(const DcmTagKey& name, std::string_view value, unsigned int multiplicy, DcmEVR evr)
{
    const char* privateCreator = checkPrivateReservationTag(name);

    switch (evr)
    {
        case EVR_UNKNOWN:
        case EVR_UNKNOWN2B:
            if (privateCreator)
            {
                DcmTag tag(name, privateCreator);
                evr = tag.getEVR();
            }
            break;
        default:
            break;
    }

    return add((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), value, multiplicy, DcmEVRToDsi(evr));
}

bool node::add(const DcmTagKey& name, int value, DcmEVR evr)
{
    const char* privateCreator = checkPrivateReservationTag(name);

    switch (evr)
    {
        case EVR_UNKNOWN:
        case EVR_UNKNOWN2B:
            if (privateCreator)
            {
                DcmTag tag(name, privateCreator);
                evr = tag.getEVR();
            }
            break;
        default:
            break;
    }

    return add((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), value, DcmEVRToDsi(evr));
}

bool node::add(const DcmTagKey& name, double value, DcmEVR evr)
{
    const char* privateCreator = checkPrivateReservationTag(name);

    switch (evr)
    {
        case EVR_UNKNOWN:
        case EVR_UNKNOWN2B:
            if (privateCreator)
            {
                DcmTag tag(name, privateCreator);
                evr = tag.getEVR();
            }
            break;
        default:
            break;
    }

    return node::add((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), value, DcmEVRToDsi(evr));
}

bool node::add64(const DcmTagKey& name, int64_t value, DcmEVR evr)
{
    const char* privateCreator = checkPrivateReservationTag(name);

    switch (evr)
    {
        case EVR_UNKNOWN:
        case EVR_UNKNOWN2B:
            if (privateCreator)
            {
                DcmTag tag(name, privateCreator);
                evr = tag.getEVR();
            }
            break;
        default:
            break;
    }

    return node::add64((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), value, DcmEVRToDsi(evr));
}

bool node::add64(const DcmTagKey& name, uint64_t value, DcmEVR evr)
{
    const char* privateCreator = checkPrivateReservationTag(name);

    switch (evr)
    {
        case EVR_UNKNOWN:
        case EVR_UNKNOWN2B:
            if (privateCreator)
            {
                DcmTag tag(name, privateCreator);
                evr = tag.getEVR();
            }
            break;
        default:
            break;
    }

    return node::add64((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), value, DcmEVRToDsi(evr));
}

node* node::setMap(
    const DcmTagKey& name, bool createItem, unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    checkPrivateReservationTag(name);

    return setMap((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(),
        createItem,
        tag_buf_size,
        str_buf_size,
        val_buf_size);
}

node* node::insertMap(
    const DcmTagKey& name, bool createItem, unsigned int tag_buf_size, unsigned int str_buf_size, unsigned int val_buf_size)
{
    checkPrivateReservationTag(name);

    return insertMap((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(),
        createItem,
        tag_buf_size,
        str_buf_size,
        val_buf_size);
}

std::string node::findString(const DcmTagKey& name, std::string_view def) const
{
    return findString((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement(), def);
}

somi::dsi::tag_item* node::findTag(const DcmTagKey& name) const
{
    return findTag((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement());
}

bool node::remove(const DcmTagKey& name)
{
    return remove((static_cast<unsigned int>(name.getGroup()) << 16) | name.getElement());
}
#endif

#ifndef _DSI_NO_DCMTK_
DcmEVR node::get_tag_evr(const somi::dsi::tag_item* item) const
{
    return item ? DsiEVRToDcm(item->config.bits.vr) : EVR_UNKNOWN;
}
#endif

somi::dsi::tag_item* node::get_tag(unsigned int pos) const
{
    if (pos >= m_num_tags)
        return nullptr;

    if ((somi::dsi::isMap(m_tags[pos]) || somi::dsi::isArray(m_tags[pos])) && !hasContainer(m_tags[pos]))
    {
        node* dsi = new node(m_tags[pos].config.bits.item_type);
        //		somiVLOG_DEBUG("read TAG SUBOBJ from %08x, %d, %08x", m_values+m_tags[pos].offset, m_tags[pos].len,
        // GetCurrentThreadId());
        if (!dsi->read(m_values + m_tags[pos].offset, m_tags[pos].len, false).good())
        {
            // somiVLOG_ERR("Can't allocated tag container [%d]", m_tags[pos].name);
            delete dsi;
            return nullptr;
        }
        m_tags[pos].container = dsi;
    }
    return &m_tags[pos];
}

somi::dsi::str_item* node::get_str(unsigned int pos) const
{
    if (pos >= m_num_strs)
        return nullptr;

    if ((somi::dsi::isMap(m_strs[pos]) || somi::dsi::isArray(m_strs[pos])) && !hasContainer(m_strs[pos]))
    {
        node* dsi = new node(m_tags[pos].config.bits.item_type);
        //		somiVLOG_DEBUG("read STR SUBOBJ from %08x, %d, %08x", m_values+m_strs[pos].offset, m_strs[pos].len,
        // GetCurrentThreadId());
        if (!dsi->read(m_values + m_strs[pos].offset, m_strs[pos].len, false).good())
        {
            // somiVLOG_ERR("Can't allocated str container [off:%d]", m_strs[pos].name_off);
            delete dsi;
            return nullptr;
        }
        m_strs[pos].container = dsi;
    }

    return &m_strs[pos];
}

somi::dsi::tag_item* node::findTag(unsigned int name) const
{
    int pos = fast_find(name);
    if (pos < 0)
        return nullptr;

    return get_tag(static_cast<unsigned int>(pos));
}

somi::dsi::str_item* node::findStr(std::string_view name) const
{
    int pos = fast_find(name, false);
    if (pos < 0)
        return nullptr;

    return get_str(static_cast<unsigned int>(pos));
}

node* node::findSubTag(unsigned int name) const
{
    return itemToNode(findTag(name));
}

node* node::findSubStr(std::string_view name) const
{
    return itemToNode(findStr(name));
}

// assign operator
node& node::operator=(const node& value) noexcept
{
    close();
    create();
    copy(value, nullptr, false);

    return *this;
}

// add operator
node& node::operator+=(const node& value) noexcept
{
    if (!m_values)
        create();

    copy(value, nullptr, false);

    return *this;
}

// копирование дерева данных из src
// если указано дерево ref то факт существования в нём поля утверждает необходимость копирования
void node::copy(const node& src, const node* ref, bool onlyTags, bool cloneRefTree)
{
    unsigned int i;

    if (src.m_type != m_type)
    {
        // сбой копирования, типы источника и назначения не совпадают
        return;
    }

    if (ref)
    {
        // указано дерево ссылок
        if (src.m_type != ref->m_type)
        {
            // сбой копирования, типы источника и ссылки не совпадают
            return;
        }

        // делаем обход ссылочных тэгов
        for (i = 0; i < ref->get_num_tags(); i++)
        {
            const somi::dsi::tag_item* refItem = ref->get_tag(i);
            const somi::dsi::tag_item* srcItem;

            // бёрем тэг-источник данных соответствующий ссылочному
            if (isMap())
            {
                srcItem = src.findTag(refItem->name);
            }
            else
            {
                srcItem = src.get_tag(i);
            }

            if (!srcItem && !cloneRefTree)
                continue;

            if (!isScalar(refItem))
            {
                // ссылка представляет собой контейнер
                if (!srcItem)
                {
                    // follow ref container
                    node* subItem = somi::dsi::isMap(refItem) ? setMap(isMap() ? refItem->name : i, true, 256, 16, 16)
                                                              : setArray(isMap() ? refItem->name : i, true, 256, 16);
                    if (!subItem)
                    {
                        // somiVLOG_ERR("Can't add container %d", refItem->name);
                        return;
                    }
                    node srcItemEmpty(somi::dsi::isMap(refItem) ? somi::dsi::item_type_t::MAP : somi::dsi::item_type_t::ARRAY);
                    srcItemEmpty.create(8, 8, 8);

                    subItem->copy(srcItemEmpty, refItem->container, onlyTags, cloneRefTree);
                }
                else if (!somi::dsi::isScalar(srcItem))
                {
                    if (DSI_ITEM_TYPE(srcItem) != DSI_ITEM_TYPE(refItem))
                    {
                        // сбой копирования, типы источника и ссылки не совпадают
                        return;
                    }
                    // sequence
                    node* subItem = somi::dsi::isMap(refItem) ? setMap(isMap() ? srcItem->name : i,
                                        true,
                                        srcItem->container->m_tags_size,
                                        srcItem->container->m_strs_size,
                                        srcItem->container->m_values_size)
                                                              : setArray(isMap() ? srcItem->name : i,
                                                                  true,
                                                                  srcItem->container->m_tags_size,
                                                                  srcItem->container->m_values_size);
                    if (!subItem)
                    {
                        // somiVLOG_ERR("Can't add container %d", srcItem->name);
                        return;
                    }
                    subItem->copy(*srcItem->container, refItem->container, onlyTags, cloneRefTree);
                }
                else
                {
                    // somiVLOG_ERR("src field %d is container but ref", srcItem->name);
                }
            }
            else
            {
                // ссылка это непосредственно значение
                if (!srcItem)
                {
                    // create empty tag to follow ref structure
                    addTag(isMap() ? refItem->name : i, refItem->config, 0, 0, 0);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::STRING)
                {
                    add(isMap() ? srcItem->name : i, src.get_string(srcItem), srcItem->multiplicy, srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                {
                    add(isMap() ? srcItem->name : i,
                        reinterpret_cast<int*>(src.get_binary(srcItem).data()),
                        srcItem->multiplicy,
                        srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                {
                    add(isMap() ? srcItem->name : i,
                        reinterpret_cast<double*>(src.get_binary(srcItem).data()),
                        srcItem->multiplicy,
                        srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::BINARY)
                {
                    //	findResponseList->addTag(recItem->name, DSI_FLAG_BINARY, record->get_tag_binary(recItem), recItem->len,
                    // recItem->multiplicy, true);
                }
                else
                {
                    // skip other types
                }
            }
        }
        if (!onlyTags)
        {
            for (i = 0; i < ref->get_num_strs(); i++)
            {
                const somi::dsi::str_item* refItem = ref->get_str(i);
                const std::string_view itemName = ref->get_str_name(refItem);
                const somi::dsi::str_item* srcItem = src.findStr(itemName);

                if (!srcItem)
                    continue;

                if (!isScalar(refItem))
                {
                    if (!isScalar(srcItem))
                    {
                        // sequence
                        node* subItem = setMap(itemName,
                            true,
                            srcItem->container->m_tags_size,
                            srcItem->container->m_strs_size,
                            srcItem->container->m_values_size);
                        if (!subItem)
                        {
                            // somiVLOG_ERR("Can't add container %s", itemName);
                            return;
                        }
                        subItem->copy(*srcItem->container, nullptr, false);
                    }
                    else
                    {
                        // somiVLOG_ERR("src field %s is container but ref", itemName);
                    }
                }
                else
                {
                    if (srcItem->config.bits.data_type == somi::dsi::data_type_t::STRING)
                    {
                        add(itemName, src.get_string(srcItem));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                    {
                        add(itemName, *(reinterpret_cast<int*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INT64)
                    {
                        add64(itemName, *(reinterpret_cast<int64_t*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::UINT64)
                    {
                        add64(itemName, *(reinterpret_cast<uint64_t*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                    {
                        add(itemName, *(reinterpret_cast<double*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::BINARY)
                    {
                        //						findResponseList->addTag(recItem->name, DSI_FLAG_BINARY,
                        // record->get_tag_binary(recItem), recItem->len, recItem->multiplicy, true);
                    }
                    else
                    {
                        // skip other types
                    }
                }
            }
        }
    }
    else
    {
        for (i = 0; i < src.get_num_tags(); i++)
        {
            const somi::dsi::tag_item* srcItem = src.get_tag(i);

            if (hasContainer(srcItem))
            {
                // sequence
                node* subItem = somi::dsi::isMap(srcItem)
                    ? setMap(isMap() ? srcItem->name : i,
                        true,
                        srcItem->container->m_tags_size,
                        srcItem->container->m_strs_size,
                        srcItem->container->m_values_size)
                    : setArray(
                        isMap() ? srcItem->name : i, true, srcItem->container->m_tags_size, srcItem->container->m_values_size);
                if (!subItem)
                {
                    // somiVLOG_ERR("Can't add container %d", srcItem->name);
                    return;
                }
                subItem->copy(*srcItem->container, nullptr, onlyTags);
            }
            else
            {
                if (srcItem->config.bits.data_type == somi::dsi::data_type_t::STRING)
                {
                    add(isMap() ? srcItem->name : i, src.get_string(srcItem), srcItem->multiplicy, srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                {
                    add(isMap() ? srcItem->name : i,
                        reinterpret_cast<int*>(src.get_binary(srcItem).data()),
                        srcItem->multiplicy,
                        srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                {
                    add(isMap() ? srcItem->name : i,
                        reinterpret_cast<double*>(src.get_binary(srcItem).data()),
                        srcItem->multiplicy,
                        srcItem->config.bits.vr);
                }
                else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::BINARY)
                {
                    //						findResponseList->addTag(recItem->name, DSI_FLAG_BINARY,
                    // record->get_tag_binary(recItem), recItem->len, recItem->multiplicy, true);
                }
                else
                {
                    // skip other types
                }
            }
        }

        if (!onlyTags)
        {
            for (i = 0; i < src.get_num_strs(); i++)
            {
                const somi::dsi::str_item* srcItem = src.get_str(i);
                if (!srcItem)
                    continue;
                const std::string_view itemName = src.get_str_name(srcItem);

                if (hasContainer(srcItem))
                {
                    // sequence
                    node* subItem = setMap(itemName,
                        true,
                        srcItem->container->m_tags_size,
                        srcItem->container->m_strs_size,
                        srcItem->container->m_values_size);
                    if (!subItem)
                    {
                        // somiVLOG_ERR("Can't add container %s", itemName);
                        return;
                    }
                    subItem->copy(*srcItem->container, nullptr, false);
                }
                else
                {
                    if (srcItem->config.bits.data_type == somi::dsi::data_type_t::STRING)
                    {
                        add(itemName, src.get_string(srcItem));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                    {
                        add(itemName, *(reinterpret_cast<int*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::INT64)
                    {
                        add64(itemName, *(reinterpret_cast<int64_t*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::UINT64)
                    {
                        add64(itemName, *(reinterpret_cast<uint64_t*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                    {
                        add(itemName, *(reinterpret_cast<double*>(src.get_binary(srcItem).data())));
                    }
                    else if (srcItem->config.bits.data_type == somi::dsi::data_type_t::BINARY)
                    {
                        //						findResponseList->addTag(recItem->name, DSI_FLAG_BINARY,
                        // record->get_tag_binary(recItem), recItem->len, recItem->multiplicy, true);
                    }
                    else
                    {
                        // skip other types
                    }
                }
            }
        }
    }
}

#if _MSC_VER
#define snprintf _snprintf
#endif

std::string node::toString(unsigned int level) const
{
    using namespace std::literals::string_view_literals;

    std::string r;
    std::string indentStr;
    char f[4096];

    if (level)
        indentStr.insert(0, level, ' ');

    // dump tags
    for (unsigned int i = 0; i < get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = get_tag(i);
        if (!item)
            continue;

        if (hasContainer(item))
        {
            r.append(f,
                static_cast<size_t>(snprintf(f,
                    sizeof(f),
                    "%sNODE [%04x,%04x]\n",
                    indentStr.c_str(),
                    (item->name >> 16) & 0xffff,
                    item->name & 0xffff)));
            r += item->container->toString(level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], STR len(%u) '",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        item->len)));
                if (item->len)
                {
                    const std::string_view p_str = get_string(item);
                    if (!p_str.empty())
                    {
                        r.append(p_str);
                    }
                }
                r.append("'\n"sv);
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], INT(%d)\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        get_value<int>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], INT64(%" PRIi64 ")\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        get_value<int64_t>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], UINT64(%" PRIu64 ")\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        get_value<uint64_t>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], DBL(%f)\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        get_value<double>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY)
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sTAG [%04x,%04x], BIN len(%u)\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        item->len)));
            }
            else if (!isScalar(*item))
            {
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sBROKEN NODE TAG [%04x,%04x]\n",
                        indentStr.c_str(),
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff)));
            }
        }
    }
    // dump strs
    for (unsigned int i = 0; i < get_num_strs(); i++)
    {
        somi::dsi::str_item* item = get_str(i);
        if (!item)
            continue;

        if (hasContainer(item))
        {
            std::string_view sv = get_str_name(item);
            r.append(f,
                static_cast<size_t>(
                    snprintf(f, sizeof(f), "%sNODE [%.*s]\n", indentStr.c_str(), static_cast<int>(sv.size()), sv.data())));
            r += item->container->toString(level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(
                        snprintf(f, sizeof(f), "%sSTR [%.*s], STR len(%u) '", indentStr.c_str(), SOMI_FMT_SV(sv), item->len)));
                if (item->len)
                {
                    const std::string_view p_str = get_string(item);
                    if (!p_str.empty())
                    {
                        r.append(p_str);
                    }
                }
                r.append("'\n"sv);
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(snprintf(
                        f, sizeof(f), "%sSTR [%.*s], INT(%d)\n", indentStr.c_str(), SOMI_FMT_SV(sv), get_value<int>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sSTR [%.*s], INT64(%" PRIi64 ")\n",
                        indentStr.c_str(),
                        SOMI_FMT_SV(sv),
                        get_value<int64_t>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sSTR [%.*s], UINT64(%" PRIu64 ")\n",
                        indentStr.c_str(),
                        SOMI_FMT_SV(sv),
                        get_value<uint64_t>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sSTR [%.*s], DBL(%f)\n",
                        indentStr.c_str(),
                        static_cast<int>(sv.size()),
                        sv.data(),
                        get_value<double>(item))));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY) {}
            else if (!isScalar(*item))
            {
                std::string_view sv = get_str_name(item);
                r.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "%sBROKEN NODE str [%.*s]\n",
                        indentStr.c_str(),
                        static_cast<int>(sv.size()),
                        sv.data())));
            }
        }
    }

    return r;
}

#ifndef _DSI_NO_DCMTK_
std::string node::toJSON(bool writeTags, bool writeStrs, const std::string& baseBulkURI, const node* ref) const
{
    return toJSONint("", writeTags, writeStrs, baseBulkURI, ref);
}

std::string node::toJSONint(
    std::string tpath, bool writeTags, bool writeStrs, const std::string& baseBulkURI, const node* ref) const
{
    using namespace std::literals::string_view_literals;

    std::string json;
    char f[1024];
    bool first = true;

    json += '{';

    if (writeTags)
    {
        std::string vrn;
        unsigned int idx = 0;
        while (true)
        {
            somi::dsi::tag_item* item = nullptr;
            if (ref)
            {
                while (idx < ref->get_num_tags())
                {
                    item = ref->get_tag(idx);
                    if (item)
                    {
                        item = findTag(item->name);
                        if (item)
                            break;
                    }
                    idx++;
                }
            }
            else
            {
                if (idx < get_num_tags())
                {
                    item = get_tag(idx);
                }
                else
                    break;
            }
            if (!item)
                break;

            if (hasContainer(item))
            {
                if (first)
                {
                    first = false;
                }
                else
                {
                    json += ',';
                }
                vrn = "SQ";
                json.append(f,
                    static_cast<size_t>(snprintf(f,
                        sizeof(f),
                        "\"%04X%04X\":{\"vr\":\"%s\",\"Value\":[",
                        (item->name >> 16) & 0xffff,
                        item->name & 0xffff,
                        vrn.c_str())));
                bool sq_first_item = true;
                for (unsigned int i = 0; i < item->container->get_num_tags(); i++)
                {
                    somi::dsi::tag_item* sq_item = item->container->get_tag(i);
                    const node* seq_container = itemToNode(sq_item);
                    if (seq_container)
                    {
                        if (sq_first_item)
                        {
                            sq_first_item = false;
                        }
                        else
                        {
                            json += ',';
                        }
                        std::string ttpath = tpath;
                        ttpath.append(f,
                            static_cast<size_t>(snprintf(f,
                                sizeof(f),
                                "%s(%04X,%04X)[%u]",
                                (tpath.length() ? "." : ""),
                                (item->name >> 16) & 0xffff,
                                item->name & 0xffff,
                                i)));
                        json += seq_container->toJSONint(ttpath, true, false, baseBulkURI, nullptr);
                    }
                    else
                        break;
                }
                json.append("]}"sv);
            }
            else
            {
                DcmEVR evr = get_tag_evr(item);

                if (evr == EVR_UNKNOWN)
                {
                    // use slow vr lookup
                    DcmTag tag(static_cast<uint16_t>(item->name >> 16) & 0xffff, item->name & 0xffff);
                    tag.lookupVRinDictionary();
                    evr = tag.getEVR();
                }

                DcmVR vr(evr);
                vrn = vr.getValidVRName();

                if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }

                    OFVector<std::string> values;
                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\"",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str())));

                    if (item->len == 0)
                    {
                        json.append("}"sv);
                    }
                    else
                    {
                        // http://dicom.nema.org/medical/dicom/current/output/html/part18.html#chapter_F
                        json.append(",\"Value\":["sv);
                        getStrings(item, values);
                        for (size_t r = 0; r < values.size(); r++)
                        {
                            if (r)
                            {
                                json += ',';
                            }
                            if (evr == EVR_PN)
                            {
                                json.append("{\"Alphabetic\":"sv);
                            }
                            json += somi::strutil::json_quoted_string(values[r].c_str(), values[r].length());
                            if (evr == EVR_PN)
                            {
                                json += '}';
                            }
                        }
                        json.append("]}"sv);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\"",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str())));
                    if (item->len == 0)
                    {
                        json.append("}"sv);
                    }
                    else
                    {
                        json.append(",\"Value\":["sv);

                        for (unsigned int i = 0; i < item->multiplicy; i++)
                        {
                            if (i)
                                json += ',';
                            sprintf(f, "%d", (reinterpret_cast<int*>(m_values + item->offset))[i]);
                            json += f;
                        }

                        json.append("]}"sv);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\"",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str())));
                    if (item->len == 0)
                    {
                        json.append("}"sv);
                    }
                    else
                    {
                        json.append(",\"Value\":["sv);

                        for (unsigned int i = 0; i < item->multiplicy; i++)
                        {
                            if (i)
                                json += ',';

#ifdef _MSC_VER
                            _i64toa((reinterpret_cast<int64_t*>(m_values + item->offset))[i], f, 10);
#else
                            sprintf(f, "%" PRIi64, (reinterpret_cast<int64_t*>(m_values + item->offset))[i]);
#endif
                            json += f;
                        }

                        json.append("]}"sv);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\"",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str())));
                    if (item->len == 0)
                    {
                        json.append("}"sv);
                    }
                    else
                    {
                        json.append(",\"Value\":["sv);

                        for (unsigned int i = 0; i < item->multiplicy; i++)
                        {
                            if (i)
                                json += ',';

#ifdef _MSC_VER
                            _ui64toa((reinterpret_cast<uint64_t*>(m_values + item->offset))[i], f, 10);
#else
                            sprintf(f, "%" PRIu64, (reinterpret_cast<uint64_t*>(m_values + item->offset))[i]);
#endif
                            json += f;
                        }

                        json.append("]}"sv);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\"",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str())));
                    if (item->len == 0)
                    {
                        json.append("}"sv);
                    }
                    else
                    {
                        json.append(",\"Value\":["sv);

                        for (unsigned int i = 0; i < item->multiplicy; i++)
                        {
                            if (i)
                                json += ',';
                            switch (evr)
                            {
                                case EVR_FL:
                                    OFStandard::ftoa(f,
                                        sizeof(f),
                                        (reinterpret_cast<const double*>(
                                            reinterpret_cast<const void*>(m_values + item->offset)))[i],
                                        0,
                                        0,
                                        8 /* FLT_DIG + 2 for DICOM FL */);
                                    break;
                                case EVR_FD:
                                    OFStandard::ftoa(f,
                                        sizeof(f),
                                        (reinterpret_cast<const double*>(
                                            reinterpret_cast<const void*>(m_values + item->offset)))[i],
                                        0,
                                        0,
                                        17 /* DBL_DIG + 2 for DICOM FD */);
                                    break;
                                default:
                                    sprintf(f,
                                        "%8.8f",
                                        (reinterpret_cast<const double*>(
                                            reinterpret_cast<const void*>(m_values + item->offset)))[i]);
                            }
                            json += f;
                        }

                        json.append("]}"sv);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    std::string ttpath = tpath;
                    ttpath.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "%s(%04X,%04X)",
                            (tpath.length() ? "." : ""),
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff)));
                    ttpath = baseBulkURI + somi::url::Encode(ttpath);

                    json.append(f,
                        static_cast<size_t>(snprintf(f,
                            sizeof(f),
                            "\"%04X%04X\":{\"vr\":\"%s\",\"BulkDataURI\":\"%s\"}",
                            (item->name >> 16) & 0xffff,
                            item->name & 0xffff,
                            vrn.c_str(),
                            ttpath.c_str())));
                }
            }
            idx++;
        }
    }
    // dump strs
    if (writeStrs)
    {
        for (unsigned int i = 0; i < get_num_strs(); i++)
        {
            somi::dsi::str_item* item = get_str(i);
            if (!item)
                continue;

            if (hasContainer(item))
            {
                if (first)
                {
                    first = false;
                }
                else
                {
                    json += ',';
                }
                std::string_view sv = get_str_name(item);
                json.append(
                    f, static_cast<size_t>(snprintf(f, sizeof(f), "\"%.*s\":", static_cast<int>(sv.size()), sv.data())));

                json += item->container->toJSONint("", false, true, baseBulkURI, nullptr);
            }
            else
            {
                if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    std::string_view sv = get_str_name(item);
                    json.append(
                        f, static_cast<size_t>(snprintf(f, sizeof(f), "\"%.*s\":", static_cast<int>(sv.size()), sv.data())));


                    if (item->len == 0)
                    {
                        json.append("null"sv);
                    }
                    else
                    {
                        const std::string_view s1 = get_string(item);
                        json += somi::strutil::json_quoted_string(s1);
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    if (item->len == 0)
                    {
                        json.append("null"sv);
                    }
                    else
                    {
                        std::string_view sv = get_str_name(item);
                        json.append(f,
                            static_cast<size_t>(snprintf(
                                f, sizeof(f), "\"%.*s\":%d", static_cast<int>(sv.size()), sv.data(), get_value<int>(item))));
                    }
                }
                else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
                {
                    if (first)
                    {
                        first = false;
                    }
                    else
                    {
                        json += ',';
                    }
                    if (item->len == 0)
                    {
                        json.append("null"sv);
                    }
                    else
                    {
                        std::string_view sv = get_str_name(item);
                        json.append(f,
                            static_cast<size_t>(snprintf(f,
                                sizeof(f),
                                "\"%.*s\":%8.8f",
                                static_cast<int>(sv.size()),
                                sv.data(),
                                get_value<double>(item))));
                    }
                }
            }
        }
    }

    json += '}';

    return json;
}
#endif

void node::dump(const std::function<void(std::string_view)>& logger, unsigned int level) const
{
    std::string buffer;

    // start capacity, enough for most cases
    buffer.reserve(65536);

    dump(buffer, logger, level);
}

void node::dump(std::string& buffer, const std::function<void(std::string_view)>& logger, unsigned int level) const
{
    std::string indentStr;

    if (!logger)
        return;

    if (level)
        indentStr.insert(0, level, ' ');

    // dump tags
    for (unsigned int i = 0; i < get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = get_tag(i);
        if (!item)
            continue;

        if (hasContainer(item))
        {
            logger(somi::strutil::format(buffer,
                indentStr.length() + 64,
                "%sNODE [%04x,%04x]",
                indentStr.c_str(),
                (item->name >> 16) & 0xffff,
                item->name & 0xffff));

            item->container->dump(logger, level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                std::string_view sv = get_string(item, "");

                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sTAG [%08x], STR len(%u) '%.*s'",
                    indentStr.c_str(),
                    item->name,
                    item->len,
                    SOMI_FMT_SV(sv)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 64,
                    "%sTAG [%08x], INT(%d)",
                    indentStr.c_str(),
                    item->name,
                    get_value<int>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
            {
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 64,
                    "%sTAG [%08x], INT64(%" PRIi64 ")",
                    indentStr.c_str(),
                    item->name,
                    get_value<int64_t>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
            {
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 64,
                    "%sTAG [%08x], UINT64(%" PRIu64 ")",
                    indentStr.c_str(),
                    item->name,
                    get_value<uint64_t>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 64,
                    "%sTAG [%08x], DBL(%f)",
                    indentStr.c_str(),
                    item->name,
                    get_value<double>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY)
            {
                logger(somi::strutil::format(
                    buffer, indentStr.length() + 64, "%sTAG [%08x], BIN len(%u)", indentStr.c_str(), item->name, item->len));
            }
            else if (!isScalar(*item))
            {
                logger(somi::strutil::format(
                    buffer, indentStr.length() + 64, "%sBROKEN NODE TAG [%08x]", indentStr.c_str(), item->name));
            }
        }
    }
    // dump strs
    for (unsigned int i = 0; i < get_num_strs(); i++)
    {
        somi::dsi::str_item* item = get_str(i);
        if (!item)
            continue;

        if (hasContainer(item))
        {
            std::string_view sn = get_str_name(item);
            logger(
                somi::strutil::format(buffer, indentStr.length() + 65000, "%sNODE [%.*s]", indentStr.c_str(), SOMI_FMT_SV(sn)));
            item->container->dump(logger, level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                std::string_view sn = get_str_name(item);
                std::string_view sv = get_string(item, "");
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sSTR [%.*s], STR len(%u) %.*s",
                    indentStr.c_str(),
                    SOMI_FMT_SV(sn),
                    item->len,
                    SOMI_FMT_SV(sv)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                std::string_view sn = get_str_name(item);
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sSTR [%.*s], INT(%d)",
                    indentStr.c_str(),
                    SOMI_FMT_SV(sn),
                    get_value<int>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INT64)
            {
                std::string_view sn = get_str_name(item);
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sSTR [%.*s], INT64(%" PRIi64 ")",
                    indentStr.c_str(),
                    SOMI_FMT_SV(sn),
                    get_value<int64_t>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::UINT64)
            {
                std::string_view sn = get_str_name(item);
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sSTR [%.*s], UINT64(%" PRIu64 ")",
                    indentStr.c_str(),
                    SOMI_FMT_SV(sn),
                    get_value<uint64_t>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                std::string_view sn = get_str_name(item);
                logger(somi::strutil::format(buffer,
                    indentStr.length() + 65000,
                    "%sSTR [%.*s], DBL(%f)",
                    indentStr.c_str(),
                    SOMI_FMT_SV(sn),
                    get_value<double>(item)));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY) {}
            else if (!isScalar(*item))
            {
                std::string_view sn = get_str_name(item);
                logger(somi::strutil::format(
                    buffer, indentStr.length() + 65000, "%sBROKEN NODE str [%.*s]", indentStr.c_str(), SOMI_FMT_SV(sn)));
            }
        }
    }
}

#ifndef _DSI_NO_DCMTK_
OFCondition node::copyToDcmFile(DcmFileFormat* dfile) const
{
    if (!dfile)
        return EC_IllegalCall;

    return copyToDataset(dfile->getDataset(), dfile->getMetaInfo());
}

static DcmTagKey calcPrivateReservationTag(const DcmTagKey& privateKey)
{
    DcmTagKey reservationTag(0xFFFF, 0xFFFF);
    // if not a private key is given return "error"
    if (!privateKey.isPrivate())
        return reservationTag;
    // if the private key given is already a reservation key, return it
    if (privateKey.isPrivateReservation())
        return privateKey;

    // Calculate corresponding private creator element
    Uint16 elemNo = privateKey.getElement();
    // Get yz from given element number wxyz, groups stays the same
    elemNo = OFstatic_cast(Uint16, elemNo >> 8);
    reservationTag.setGroup(privateKey.getGroup());
    reservationTag.setElement(elemNo);
    return reservationTag;
}

std::string node::getPrivateCreator(const DcmTag& tag) const
{
    std::string creator;

    if (!tag.isPrivate() || tag.isPrivateReservation())
        return creator;

    DcmTagKey reservationKey = calcPrivateReservationTag(tag);

    const somi::dsi::tag_item* item = findTag(reservationKey);
    if (item)
    {
        getString(item, creator);
    }

    if (!creator.length() && tag.getGroup() == 0x7D73)
        creator = "NS SOMI";

    return creator;
}

static OFCondition addPrivateTagReservation(DcmItem* item /* in */, DcmTag& tag /* in */)
{
    OFCondition result;
    // if this is already a private reservation, there is nothing to do
    if (!tag.isPrivateReservation())
    {
        DcmTagKey reservationKey = calcPrivateReservationTag(tag);
        if (reservationKey == DCM_UndefinedTagKey)
        {
            std::string msg("Path evaluation error: Unable to compute private reservation for tag: ");
            msg += tag.toString();
            return makeOFCondition(OFM_dcmdata, 25, OF_error, msg.c_str());
        }
        if (!item->tagExists(reservationKey))
        {
            if (tag.getPrivateCreator().empty())
            {
                std::string msg("Path evaluation error: Unable to get private creator name of reservation for tag: ");
                msg += tag.toString();
                return makeOFCondition(OFM_dcmdata, 25, OF_error, msg.c_str());
            }
            return item->putAndInsertOFStringArray(reservationKey, OFString(tag.getPrivateCreator()));
        }
        else
        {
            // todo: match tag private creator and content of the reservationKey ? mb good idea ?
        }
    }
    return EC_Normal;
}

OFCondition node::copyToDataset(DcmItem* dset, DcmItem* meta) const
{
    unsigned int i;

    if (!dset)
        return EC_IllegalCall;

    for (i = 0; i < get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = get_tag(i);
        if (!item)
            continue;

        Uint16 item_group = static_cast<uint16_t>(item->name >> 16) & 0xFFFF, item_element = item->name & 0xFFFF;
        DcmEVR evr = DsiEVRToDcm(item->config.bits.vr);
        DcmTag t;

        if (evr != EVR_UNKNOWN)
        {
            t = DcmTag(item_group, item_element, evr);
        }
        else
        {
            t = DcmTag(item_group, item_element);
        }

        if (t.isPrivate())
        {
            std::string privateCreator = getPrivateCreator(t);
            if (privateCreator.length())
            {
                t.setPrivateCreator(privateCreator.c_str());
                addPrivateTagReservation((item_group == 2 && meta) ? meta : dset, t);
            }
        }

        DcmElement* dce = nullptr;
        if (DcmItem::newDicomElementWithVR(dce, t).bad() || dce == nullptr)
        {
            // somiVLOG_DEBUG("failed to export element (%04x, %04x)", item_group, item_element);
            continue;
        }

        if (dce->getVR() == EVR_SQ && hasContainer(item))
        {
            OFCondition ec = ((item_group == 2 && meta) ? meta : dset)->insert(dce);
            if (ec.bad())
            {
                return ec;
            }

            unsigned int seq_num_items = item->container->get_num_tags();

            for (unsigned int idx = 0; idx < seq_num_items; idx++)
            {
                somi::dsi::tag_item* tag_container = item->container->get_tag(idx);
                const node* seq_container = itemToNode(tag_container);

                if (!seq_container)
                    return EC_InternalError;

                DcmItem* dsetq = new DcmItem();
                if (!dsetq)
                    return EC_MemoryExhausted;
                ec = seq_container->copyToDataset(dsetq);
                if (ec.bad())
                {
                    delete dsetq;
                    return ec;
                }
                ec = OFstatic_cast(DcmSequenceOfItems*, dce)->insert(dsetq);
                if (ec.bad())
                {
                    return ec;
                }
            }
        }
        else
        {
            evr = dce->ident();
            bool processed = false;

            // small optimization
            if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                unsigned int vm = item->multiplicy;

                switch (evr)
                {
                    case EVR_US:
                        if (vm)
                        {
                            std::vector<Uint16> va(vm);
                            for (unsigned int k = 0; k < vm; k++)
                            {
                                va[k] = static_cast<Uint16>(get_value<int>(item, k) & 0xffff);
                            }
                            dce->putUint16Array(va.data(), vm);
                            processed = true;
                        }
                        break;
                    case EVR_SS:
                        if (vm)
                        {
                            std::vector<Sint16> va(vm);
                            for (unsigned int k = 0; k < vm; k++)
                            {
                                va[k] = static_cast<Sint16>(get_value<int>(item, k) & 0xffff);
                            }
                            dce->putSint16Array(va.data(), vm);
                            processed = true;
                        }
                        break;
                    case EVR_UL:
                        if (vm)
                        {
                            std::vector<Uint32> va(vm);
                            for (unsigned int k = 0; k < vm; k++)
                            {
                                va[k] = static_cast<Uint32>(get_value<int>(item, k));
                            }
                            dce->putUint32Array(va.data(), vm);
                            processed = true;
                        }
                        break;
                    case EVR_SL:
                        if (vm)
                        {
                            std::vector<Sint32> va(vm);
                            for (unsigned int k = 0; k < vm; k++)
                            {
                                va[k] = get_value<int>(item, k);
                            }
                            dce->putSint32Array(va.data(), vm);
                            processed = true;
                        }
                        break;
                    default:
                        processed = false;
                }
            }

            if (!processed
                && (item->config.bits.data_type == somi::dsi::data_type_t::STRING
                    || item->config.bits.data_type == somi::dsi::data_type_t::INTEGER
                    || item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE
                    || item->config.bits.data_type == somi::dsi::data_type_t::INT64
                    || item->config.bits.data_type == somi::dsi::data_type_t::UINT64))
            {
                std::string str;

                node::getString(item, str);
                if (str.length())
                {
                    OFCondition ec = dce->putString(str.c_str());
                    if (ec != EC_Normal)
                    {
                        // somiVLOG_DEBUG("failed to put/export element (%04x, %04x)", item_group, item_element);
                        delete dce;
                        continue;
                    }
                }
            }
            OFCondition ec = ((item_group == 2 && meta) ? meta : dset)->insert(dce);
            if (ec.bad())
            {
                return ec;
            }
        }
    }
    return EC_Normal;
}
#endif


bool node::writeXML([[maybe_unused]] std::ostream& out, [[maybe_unused]] bool writeTags, [[maybe_unused]] bool writeStrs) const
{
    // not implemented
    return false;
}

bool node::writeXML(
    [[maybe_unused]] const std::string& fileName, [[maybe_unused]] bool writeTags, [[maybe_unused]] bool writeStrs) const
{
    // not implemented
    return false;
}

#ifdef _DEBUG
void dsi_dump(somi::dsi::node* dsi, unsigned int level)
{
    // dump tags
    for (unsigned int i = 0; i < dsi->get_num_tags(); i++)
    {
        somi::dsi::tag_item* item = dsi->get_tag(i);
        if (!item)
            continue;

        if (level)
        {
            for (int l = 0; l < level; l++)
                printf(" ");
        }
        if (item->container && ((item->flags & DSI_VALID_NODE) == DSI_VALID_NODE))
        {
            printf("NODE [%04x,%04x]\n", (item->name >> 16) & 0xffff, item->name & 0xffff);
            dsi_dump(item->container, level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                std::string_view sv = dsi->get_string(item, "");
                printf("TAG [%d], STR len(%d) '%.*s'\n", item->name, item->len, SOMI_FMT_SV(sv));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                printf("TAG [%d], INT(%d)\n", item->name, dsi->get_tag_integer(item));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                printf("TAG [%d], DBL(%f)\n", item->name, dsi->get_tag_double(item));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY) {}
            else if (item->flags & DSI_FLAG_NODE)
            {
                printf("BROKEN NODE TAG [%d]\n", item->name);
            }
        }
    }
    // dump strs
    for (unsigned int i = 0; i < dsi->get_num_strs(); i++)
    {
        somi::dsi::str_item* item = dsi->get_str(i);
        if (!item)
            continue;

        if (level)
        {
            for (int l = 0; l < level; l++)
                printf(" ");
        }
        if (item->container && ((item->flags & DSI_VALID_NODE) == DSI_VALID_NODE))
        {
            std::string_view sv = dsi->get_str_name(item);
            printf("NODE [%.*s]\n", SOMI_FMT_SV(sv));
            dsi_dump(item->container, level + 1);
        }
        else
        {
            if (item->config.bits.data_type == somi::dsi::data_type_t::STRING)
            {
                std::string_view sv = dsi->get_str_name(item);
                printf("STR [%.*s], STR len(%d)\n", SOMI_FMT_SV(sv), item->len);
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::INTEGER)
            {
                std::string_view sv = dsi->get_str_name(item);
                printf("STR [%.*s], INT(%d)\n", SOMI_FMT_SV(sv), dsi->get_str_integer(item));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::DOUBLE)
            {
                std::string_view sv = dsi->get_str_name(item);
                printf("STR [%.*s], DBL(%f)\n", SOMI_FMT_SV(sv), dsi->get_str_double(item));
            }
            else if (item->config.bits.data_type == somi::dsi::data_type_t::BINARY) {}
            else if (item->flags & DSI_FLAG_NODE)
            {
                std::string_view sv = dsi->get_str_name(item);
                printf("BROKEN NODE str [%.*s]\n", SOMI_FMT_SV(sv));
            }
        }
    }
}
#endif
}
}
