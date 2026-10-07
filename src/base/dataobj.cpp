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

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcofsetl.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/ofstream.h>
#include <stdio.h>
#include <somi/dicom/path.h>

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
#include <somi/dsi.h>
#include <somi/net/session.h>
#endif
#include <somi/dataobj.h>
#include <somi/error.h>
#include <somi/base/error.h>
#include <somi/utils/strutil.h>
#include <cstdint>
#include <fstream>
#include <list>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

class DcmObject;

namespace somi
{

namespace data
{

static OFCondition checkPrivateTagReservation(DcmItem* item /* in */, DcmTag& tag /* in/out */);
static OFCondition addPrivateTagReservation(DcmItem* item /* in */, DcmTag& tag /* in */);

object::object() noexcept
: m_dff(nullptr)
, m_dset(nullptr)
, m_dmeta(nullptr)
, m_item(nullptr)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(nullptr)
#endif
, m_rejected(0)
, m_freeDataAtExit(true)
, m_checkPrivateReservations(false)
{
}

object::object(DcmFileFormat* dff, const char* storageName, bool free_at_exit) noexcept
: m_dff(dff)
, m_dset(dff->getDataset())
, m_dmeta(dff->getMetaInfo())
, m_item(nullptr)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(nullptr)
#endif
, m_rejected(0)
, m_freeDataAtExit(free_at_exit)
, m_checkPrivateReservations(false)
{
    if (storageName)
        m_storageName = storageName;
}

object::object(DcmDataset* dset, DcmMetaInfo* dmeta, const char* storageName, bool free_at_exit) noexcept
: m_dff(nullptr)
, m_dset(dset)
, m_dmeta(dmeta)
, m_item(nullptr)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(nullptr)
#endif
, m_rejected(0)
, m_freeDataAtExit(free_at_exit)
, m_checkPrivateReservations(false)
{
    if (storageName)
        m_storageName = storageName;
}

object::object(DcmItem* item, bool free_at_exit) noexcept
: m_dff(nullptr)
, m_dset(nullptr)
, m_dmeta(nullptr)
, m_item(item)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(nullptr)
#endif
, m_rejected(0)
, m_freeDataAtExit(free_at_exit)
, m_checkPrivateReservations(false)
{
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
object::object(somi::dsi::node* dsi, const char* storageName, bool free_at_exit) noexcept
: m_dff(nullptr)
, m_dset(nullptr)
, m_dmeta(nullptr)
, m_item(nullptr)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(dsi)
#endif
, m_rejected(0)
, m_freeDataAtExit(free_at_exit)
, m_checkPrivateReservations(false)
{
    if (storageName)
        m_storageName = storageName;
}
#endif

object::object(const object& that) noexcept
: m_dff(nullptr)
, m_dset(nullptr)
, m_dmeta(nullptr)
, m_item(nullptr)
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_index(nullptr)
#endif
, m_rejected(0)
, m_freeDataAtExit(true)
, m_checkPrivateReservations(false)
{
    *this = that;
}

object::object(object&& that) noexcept
: m_storageName(std::move(that.m_storageName))
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
, m_session(std::move(that.m_session))
#endif
{
    m_dff = that.m_dff;
    that.m_dff = nullptr;
    m_dset = that.m_dset;
    that.m_dset = nullptr;
    m_dmeta = that.m_dmeta;
    that.m_dmeta = nullptr;
    m_item = that.m_item;
    that.m_item = nullptr;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_index = that.m_index;
    that.m_index = nullptr;
#endif
    m_checkPrivateReservations = that.m_checkPrivateReservations;
    m_freeDataAtExit = that.m_freeDataAtExit;
    that.m_freeDataAtExit = false;
    m_rejected = that.m_rejected;
}

object& object::operator=(const object& that)
{
    if (this != &that)
    {
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (that.m_index)
        {
            // free dicom data sets
            freeDSet();

            // copy dsi object if diff pointers
            if (m_index != that.m_index)
            {
                freeIndex();
                if (that.m_index)
                    m_index = new somi::dsi::node(*that.m_index);
                m_freeDataAtExit = true;
            }
        }
        else
#endif
        {
            // free dsi object if available
            freeIndex();

            if (that.m_dff)
            {
                if (that.m_dff != m_dff)
                {
                    freeDSet();

                    m_dff = new DcmFileFormat(*that.m_dff);
                    m_dset = m_dff->getDataset();
                    m_dmeta = m_dff->getMetaInfo();

                    m_freeDataAtExit = true;
                }
            }
            else if (that.m_dset || that.m_dmeta)
            {
                if (that.m_dset != m_dset || that.m_dmeta != m_dmeta)
                {
                    freeDSet();

                    m_dff = NULL;
                    if (that.m_dset)
                        m_dset = new DcmDataset(*that.m_dset);
                    if (that.m_dmeta)
                        m_dmeta = new DcmMetaInfo(*that.m_dmeta);

                    m_freeDataAtExit = true;
                }
            }
            else if (that.m_item)
            {
                if (that.m_item != m_item)
                {
                    freeDSet();

                    m_dff = nullptr;
                    m_dset = nullptr;
                    m_dmeta = nullptr;
                    m_item = new DcmItem(*that.m_item);

                    m_freeDataAtExit = true;
                }
            }
        }
        m_checkPrivateReservations = that.m_checkPrivateReservations;
        m_storageName = that.m_storageName;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        m_session = that.m_session;
#endif
        m_rejected = 0;
    }

    return *this;
}

object::~object()
{
    free();
}

void object::freeIndex()
{
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_freeDataAtExit && m_index)
    {
        delete m_index;
        m_index = NULL;
    }
#endif
}

void object::freeDSet()
{
    if (m_freeDataAtExit)
    {
        if (m_dff)
        {
            delete m_dff;
        }
        else
        {
            if (m_dset)
                delete m_dset;
            if (m_dmeta)
                delete m_dmeta;
            if (m_item)
                delete m_item;
        }
        m_dff = nullptr;
        m_dset = nullptr;
        m_dmeta = nullptr;
        m_item = nullptr;
    }
}

void object::free()
{
    if (m_freeDataAtExit)
    {
        freeIndex();
        freeDSet();
    }

    m_checkPrivateReservations = false;
    m_freeDataAtExit = true;
}

object* object::attach(const object& that)
{
    m_dff = that.m_dff;
    m_dset = that.m_dset;
    m_dmeta = that.m_dmeta;
    m_item = that.m_item;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_index = that.m_index;
    m_session = that.m_session;
#endif
    m_checkPrivateReservations = that.m_checkPrivateReservations;
    m_storageName = that.m_storageName;

    m_freeDataAtExit = false;

    return this;
}

OFCondition object::iterate_rw(
    somi::dicom::Path& path, size_t cur_pos, const std::function<void(const somi::dicom::Path& path, object& dataset)>& func)
{
    if (!func || path.nodes().empty())
        return EC_IllegalParameter;

    size_t path_size = path.nodes().size();
    if (cur_pos == (path_size - 1))
    {
        // последний элемент пути
        func(path, *this);
        return EC_Normal;
    }

    // берём параметры текущего элемента пути
    somi::dicom::PathNode& cur_node = path.nodes()[cur_pos];

    // не последовательность, ошибка шаблона пути
    if (cur_node.getEVR() != EVR_SQ)
        return EC_IllegalParameter;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // берём ссылку на набор данных искомого узла
        somi::dsi::node* index
            = m_index->findSubTag((static_cast<unsigned int>(cur_node.getGroup()) << 16) | cur_node.getElement());

        // запоминаем номер требуемого элемента SQ
        long itemNo = cur_node.getItemNo();

        if (!index)
        {
            // создаём
            index = m_index->addSubItem((static_cast<unsigned int>(cur_node.getGroup()) << 16) | cur_node.getElement());
            if (!index)
                return EC_MemoryExhausted;
        }

        // секвенция в dsi устроена как массив узлов с индексами 0..(size-1)
        if (itemNo >= 0)
        {
            // указан номер элемента
            unsigned int itemNo_ = static_cast<unsigned int>(itemNo);
            // если элемента нет
            if (itemNo_ >= index->get_num_tags())
            {
                // дополняем SQ новым(и) Item
                unsigned int last_tag = index->get_num_tags() ? (index->get_tag(index->get_num_tags() - 1)->name + 1) : 0;
                while (itemNo_ >= index->get_num_tags())
                {
                    if (!index->addSubItem(last_tag++))
                        return EC_MemoryExhausted;
                }
            }
            somi::dsi::node* sub_item = dsiTagItem2Object(index->get_tag(itemNo_));
            // если элемента нет - не проблема
            if (!sub_item)
                return EC_Normal;
            // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
            return somi::data::object(sub_item, nullptr, false).iterate_rw(path, cur_pos + 1, func);
        }

        // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
        unsigned int num_items = index->get_num_tags();
        for (unsigned int i = 0; i < num_items; ++i)
        {
            somi::dsi::node* sub_item = dsiTagItem2Object(index->get_tag(i));
            if (!sub_item)
                return EC_IllegalCall;
            cur_node.setItemNo(i);
            // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
            OFCondition cond = somi::data::object(sub_item, nullptr, false).iterate_rw(path, cur_pos + 1, func);
            if (cond.bad())
                return cond;
        }
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = NULL;

    if (cur_node.getGroup() == 0002)
    {
        dataSet = m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                     : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
    }
    else
    {
        dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
    }
    if (!dataSet)
        return EC_IllegalCall;

    DcmElement* element = nullptr;
    DcmTag tag(cur_node.getGroup(), cur_node.getElement(), cur_node.getPrivCreator());

    OFCondition cond = dataSet->findAndGetElement(tag, element);

    // узла нет
    if (cond.bad())
    {
        // создаём узел
        cond = DcmItem::newDicomElementWithVR(element, tag);
        if (cond.bad())
            return cond;
        cond = dataSet->insert(element, true);
        if (cond.bad())
        {
            delete element;
            return cond;
        }
    }

    if (element->ident() != EVR_SQ)
    {
        // путь прервался, в дереве данных расположена не последовательность
        return EC_Normal;
    }

    DcmSequenceOfItems* seq = reinterpret_cast<DcmSequenceOfItems*>(element);

    long itemNo = cur_node.getItemNo();
    if (itemNo >= 0)
    {
        // указан номер элемента
        unsigned long itemNo_ = static_cast<unsigned long>(itemNo);

        DcmItem* sub_item = seq->getItem(itemNo_);
        if (!sub_item)
        {
            // дополняем список items слева до требуемого размера
            while (itemNo_ >= seq->card())
            {
                sub_item = new DcmItem();
                if (!sub_item)
                    return EC_MemoryExhausted;

                cond = seq->insert(sub_item);
                if (cond.bad())
                {
                    delete sub_item;
                    return cond;
                }
            }
            if (!sub_item)
                return EC_InternalError;
        }
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_SQ)
            return EC_Normal;

        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        return somi::data::object(sub_item, false).iterate_rw(path, cur_pos + 1, func);
    }

    // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
    unsigned long num_items = seq->card();
    for (unsigned long i = 0; i < num_items; ++i)
    {
        DcmItem* sub_item = seq->getItem(i);
        // если элемента нет - не проблема
        if (!sub_item)
            return EC_Normal;
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_SQ)
            return EC_Normal;
        cur_node.setItemNo(i);
        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        cond = somi::data::object(sub_item, false).iterate_rw(path, cur_pos + 1, func);
        if (cond.bad())
            return cond;
    }
    return EC_Normal;
}

OFCondition object::iterate_ro(somi::dicom::Path& path,
    size_t cur_pos,
    const std::function<void(const somi::dicom::Path& path, const object& dataset)>& func) const
{
    if (!func || path.nodes().empty())
        return EC_IllegalParameter;

    size_t path_size = path.nodes().size();
    if (cur_pos == (path_size - 1))
    {
        // последний элемент пути
        func(path, *this);
        return EC_Normal;
    }

    // берём параметры текущего элемента пути
    somi::dicom::PathNode& cur_node = path.nodes()[cur_pos];

    // не последовательность, ошибка шаблона пути
    if (cur_node.getEVR() != EVR_SQ)
        return EC_IllegalParameter;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // берём ссылку на набор данных искомого узла
        somi::dsi::node* index
            = m_index->findSubTag((static_cast<unsigned int>(cur_node.getGroup()) << 16) | cur_node.getElement());

        // запоминаем номер требуемого элемента SQ
        long itemNo = cur_node.getItemNo();

        if (!index)
        {
            // путь прервался
            return EC_Normal;
        }

        // секвенция в dsi устроена как массив узлов с индексами 0..(size-1)
        if (itemNo >= 0)
        {
            // указан номер элемента
            unsigned int itemNo_ = static_cast<unsigned int>(itemNo);
            // если элемента нет
            if (itemNo_ >= index->get_num_tags())
            {
                // путь прервался
                return EC_Normal;
            }
            somi::dsi::node* sub_item = dsiTagItem2Object(index->get_tag(itemNo_));
            // если элемента нет - не проблема
            if (!sub_item)
                return EC_Normal;
            // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
            return somi::data::object(sub_item, nullptr, false).iterate_ro(path, cur_pos + 1, func);
        }

        // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
        unsigned int num_items = index->get_num_tags();
        for (unsigned int i = 0; i < num_items; ++i)
        {
            somi::dsi::node* sub_item = dsiTagItem2Object(index->get_tag(i));
            if (!sub_item)
                return EC_IllegalCall;
            cur_node.setItemNo(i);
            // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
            OFCondition cond = somi::data::object(sub_item, nullptr, false).iterate_ro(path, cur_pos + 1, func);
            if (cond.bad())
                return cond;
        }
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = NULL;

    if (cur_node.getGroup() == 0002)
    {
        dataSet = m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                     : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
    }
    else
    {
        dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
    }
    if (!dataSet)
        return EC_IllegalCall;

    DcmElement* element = nullptr;
    DcmTag tag(cur_node.getGroup(), cur_node.getElement(), cur_node.getPrivCreator());

    OFCondition cond = dataSet->findAndGetElement(tag, element);

    // узла нет
    if (cond.bad())
    {
        return EC_Normal;
    }

    if (element->ident() != EVR_SQ)
    {
        // путь прервался, в дереве данных расположена не последовательность
        return EC_Normal;
    }

    DcmSequenceOfItems* seq = reinterpret_cast<DcmSequenceOfItems*>(element);

    long itemNo = cur_node.getItemNo();
    if (itemNo >= 0)
    {
        // указан номер элемента
        unsigned long itemNo_ = static_cast<unsigned long>(itemNo);
        DcmItem* sub_item = seq->getItem(itemNo_);
        // если элемента нет - не проблема
        if (!sub_item)
        {
            return EC_Normal;
        }
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_SQ)
            return EC_Normal;

        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        return somi::data::object(sub_item, false).iterate_ro(path, cur_pos + 1, func);
    }

    // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
    unsigned long num_items = seq->card();
    for (unsigned long i = 0; i < num_items; ++i)
    {
        DcmItem* sub_item = seq->getItem(i);
        // если элемента нет - не проблема
        if (!sub_item)
            return EC_Normal;
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_SQ)
            return EC_Normal;
        cur_node.setItemNo(i);
        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        cond = somi::data::object(sub_item, false).iterate_ro(path, cur_pos + 1, func);
        if (cond.bad())
            return cond;
    }
    return EC_Normal;
}

bool object::checkExists(const somi::dicom::Path& path) const
{
    if (path.nodes().empty())
        return false;

    bool r = false;
    somi::dicom::Path path_(path);

    iterate_ro(path_,
        0,
        [&r](const somi::dicom::Path& dpath, const somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.checkExists(dpath.nodes().back());
            }
        });
    return r;
}

bool object::checkExists(const somi::dicom::PathNode& node) const
{
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        somi::dsi::tag_item* tag = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!dsiTagIsSubitem(tag))
            return true;
        somi::dsi::node* item = dsiTagItem2Object(tag);
        long itemNo = node.getItemNo();
        if (itemNo < 0)
            return true;
        return item->get_tag(static_cast<unsigned int>(itemNo)) != nullptr;
    }
#endif

    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return false;

    DcmItem* dataSet = NULL;
    if (node.getGroup() == 0002)
    {
        dataSet = m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                     : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
    }
    else
    {
        dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
    }

    if (!dataSet)
        return false;

    DcmElement* element = nullptr;
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        return false;

    if (element->ident() == EVR_SQ)
    {
        long itemNo = node.getItemNo();
        if (itemNo < 0)
            return false;
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);

        return seq->getItem(static_cast<unsigned long>(itemNo)) != nullptr;
    }
    return true;
}

unsigned long object::getNumElements() const
{
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        return m_index->get_num_tags();
    }
#endif
    if (m_dset)
    {
        return m_dset->card();
    }
    if (m_item)
    {
        return m_item->card();
    }
    return 0;
}

unsigned long object::getNumElements(const somi::dicom::Path& path) const
{
    if (path.nodes().empty())
        return getNumElements();

    unsigned long r = 0;
    somi::dicom::Path path_(path);

    iterate_ro(path_,
        0,
        [&r](const somi::dicom::Path& dpath, const somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.getNumElements(dpath.nodes().back());
            }
        });
    return r;
}

unsigned long object::getNumElements(const somi::dicom::PathNode& node) const
{
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        somi::dsi::tag_item* item = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!item)
            return 0;

        if (dsiTagIsSubitem(item))
        {
            long itemNo = node.getItemNo();
            somi::dsi::node* sub_item = dsiTagItem2Object(item);
            if (!sub_item)
                return 0;
            if (itemNo < 0)
                return sub_item->get_num_tags();
            sub_item = dsiTagItem2Object(sub_item->get_tag(static_cast<unsigned int>(itemNo)));
            if (!sub_item)
                return 0;
            return sub_item->get_num_tags();
        }

        return item->multiplicy;
    }
#endif

    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return 0;

    DcmItem* dataSet = NULL;
    if (node.getGroup() == 0002)
    {
        dataSet = m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                     : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
    }
    else
    {
        dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
    }

    if (!dataSet)
        return 0;

    DcmElement* element = nullptr;
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        return 0;

    if (element->ident() == EVR_SQ)
    {
        long itemNo = node.getItemNo();
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);
        if (itemNo < 0)
            return static_cast<unsigned int>(seq->card());
        DcmItem* sub_item = seq->getItem(static_cast<unsigned long>(itemNo));
        if (!sub_item)
            return 0;
        return sub_item->card();
    }
    return static_cast<unsigned int>(element->getVM());
}

const std::string& object::getStorageName() const
{
    return m_storageName;
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
void object::setNetworkParams(const somi::net::DicomSession& session)
{
    m_session = session;
}

void object::setNetworkParams(const object& that)
{
    m_session = that.getNetworkParams();
}

const somi::net::DicomSession& object::getNetworkParams() const
{
    return m_session;
}
#endif

std::string object::getInstanceUid() const
{
    std::string uid;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        m_index->find(0x00080018, uid, "");
    }
    else
#endif
        if (m_dset)
    {
        const char* instanceUID = NULL;
        if (m_dset->findAndGetString(DCM_SOPInstanceUID, instanceUID).good() && instanceUID != NULL)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }
    else if (m_item)
    {
        const char* instanceUID = nullptr;
        if (m_item->findAndGetString(DCM_SOPInstanceUID, instanceUID).good() && instanceUID != nullptr)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }

    return uid;
}

std::string object::getSeriesInstanceUid() const
{
    std::string uid;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        m_index->find(0x0020000e, uid, "");
    }
    else
#endif
        if (m_dset)
    {
        const char* instanceUID = NULL;
        if (m_dset->findAndGetString(DCM_SeriesInstanceUID, instanceUID).good() && instanceUID != NULL)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }
    else if (m_item)
    {
        const char* instanceUID = NULL;
        if (m_item->findAndGetString(DCM_SeriesInstanceUID, instanceUID).good() && instanceUID != NULL)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }

    return uid;
}

std::string object::getStudyInstanceUid() const
{
    std::string uid;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        m_index->find(0x0020000d, uid, "");
    }
    else
#endif
        if (m_dset)
    {
        const char* instanceUID = NULL;
        if (m_dset->findAndGetString(DCM_StudyInstanceUID, instanceUID).good() && instanceUID != NULL)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }
    else if (m_item)
    {
        const char* instanceUID = NULL;
        if (m_item->findAndGetString(DCM_StudyInstanceUID, instanceUID).good() && instanceUID != NULL)
        {
            uid = instanceUID;
        }
        else
        {
            uid = "";
        }
    }

    return uid;
}

std::unique_ptr<element> object::getElement(unsigned long num) const
{
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        somi::dsi::tag_item* item = m_index->get_tag(static_cast<unsigned int>(num));

        if (!dsiTagIsSubitem(item))
            return nullptr;

        somi::dsi::node* _items = dsiTagItem2Object(item);
        if (!_items)
            return nullptr;

        somi::dsi::tag_item* subitem = _items->get_tag(static_cast<unsigned int>(num));
        if (!subitem)
            return nullptr;

        return std::make_unique<element>(_items, subitem);
    }
    else
#endif
        if (m_dset)
    {
        DcmElement* element = m_dset->getElement(num);
        if (!element)
            return nullptr;

        return std::make_unique<somi::data::element>(element);
    }
    else if (m_item)
    {
        DcmElement* element = m_item->getElement(num);
        if (!element)
            return nullptr;

        return std::make_unique<somi::data::element>(element);
    };

    return nullptr;
}

std::unique_ptr<element> object::getElement(const somi::dicom::Path& path) const
{
    DcmTag tag;
    OFCondition result;
    DcmItem* dataSet = NULL;
    DcmElement* element = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::tag_item* item = NULL;
    somi::dsi::node *index = NULL, *curIndex = NULL;

    if (m_index)
    {
        index = m_index;
    }
    else
#endif
        if (m_dset || m_item)
    {
        dataSet = reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1));
    }
    else
        return nullptr;

    auto it = path.nodes().begin();
    auto endOfPath = path.nodes().end();

    if (it == endOfPath)
        return nullptr;

    while (it != endOfPath)
    {
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (!index && !dataSet)
            return NULL;
#else
        if (!dataSet)
            return NULL;
#endif

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        curIndex = index;
        item = NULL;
#endif
        element = NULL;

        // parse tag
        tag.set(it->getGroup(), it->getElement());
        tag.setVR(it->getEVR());

        // parsing itemNo
        long itemNo = it->getItemNo();
        it++;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (index)
        {
            item = index->findTag((static_cast<unsigned int>(tag.getGroup()) << 16) | tag.getElement());
            if (!item)
                return NULL;

            if (!dsiTagIsSubitem(item))
            {
                index = NULL;
            }
            else
            {
                if (itemNo < 0)
                {
                    if (it != endOfPath)
                        return NULL;
                    break;
                }
                item = item->subitem->findTag(static_cast<unsigned int>(itemNo));
                if (!item)
                    return NULL;
                index = item->subitem;
                item = NULL;
            }
        }
        else
#endif
        {
            if (dataSet == reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1)))
            {
                // начальный выбор набора данных
                // если доступно DcmMetaInfo то предпочитаем это в случае группы 0002
                if (tag.getGroup() == 0002)
                {
                    dataSet = (m_dmeta != nullptr) ? static_cast<DcmItem*>(m_dmeta)
                                                   : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
                }
                else
                {
                    dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
                    ;
                }
                if (!dataSet)
                    return NULL;
            }

            if (dataSet->findAndGetElement(tag, element).bad() || element == NULL)
                return NULL;

            if (element->ident() == EVR_SQ)
            {
                DcmSequenceOfItems* seq = NULL;
                seq = OFstatic_cast(DcmSequenceOfItems*, element);

                if (!seq)
                    return NULL;

                if (itemNo < 0 || itemNo >= static_cast<int>(seq->card()))
                    return NULL;

                dataSet = seq->getItem(static_cast<unsigned long>(itemNo));
            }
            else
            {
                dataSet = NULL;
            }
        }
    }

    std::unique_ptr<somi::data::element> m;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (item && curIndex)
    {
        m.reset(new somi::data::element(curIndex, item));
    }
    else
#endif
        if (element)
        m.reset(new somi::data::element(element));

    return m;
}

// caller is responsible for freeing
std::unique_ptr<element> object::getElement(const std::string& path) const
{
    somi::dicom::Path int_path;

    if (int_path.parse(path, false).bad())
        return nullptr;

    return getElement(int_path);
}

object::match_result object::getElement(
    const somi::dicom::Path& path, std::string& strRes, long int& intRes, double& dblRes, bool asString, DcmEVR* evr) const
{
    DcmTag tag;
    OFCondition result;
    DcmItem* dataSet = NULL;
    DcmElement* element = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::tag_item* item = NULL;
    somi::dsi::node *index = NULL, *curIndex = NULL;
#endif

    if (evr)
        *evr = EVR_UNKNOWN;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        index = m_index;
    }
    else
#endif
        if (m_dset || m_item)
    {
        dataSet = reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1));
    }
    else
        return morNotFound;

    auto it = path.nodes().begin();
    auto endOfPath = path.nodes().end();
    while (it != endOfPath)
    {
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (!index && !dataSet)
            return morNotFound;
#else
        if (!dataSet)
            return morNotFound;
#endif

        element = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        curIndex = index;
        item = NULL;
#endif

        // parse tag
        tag.set(it->getGroup(), it->getElement());
        tag.setVR(it->getEVR());

        // parsing itemNo
        long itemNo = it->getItemNo();
        it++;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (index)
        {
            item = index->findTag((static_cast<unsigned int>(tag.getGroup()) << 16) | tag.getElement());
            if (!item)
            {
                if (evr)
                {
                    while (it != endOfPath)
                    {
                        tag.set(it->getGroup(), it->getElement());
                        tag.setVR(it->getEVR());
                        it++;
                    }
                    if (tag.isUnknownVR())
                        tag.lookupVRinDictionary();
                    *evr = tag.getEVR();
                }
                return morNotFound;
            }

            if (evr)
            {
                *evr = index->get_tag_evr(item);
                if (*evr == EVR_UNKNOWN)
                {
                    tag.lookupVRinDictionary();
                    *evr = tag.getEVR();
                }
            }

            if (!dsiTagIsSubitem(item))
            {
                index = NULL;
            }
            else
            {
                if (itemNo < 0)
                    return morNotFound;
                item = item->subitem->findTag(static_cast<unsigned int>(itemNo));
                if (!item)
                    return morNotFound;
                index = item->subitem;
                item = NULL;
            }
        }
        else
#endif
        {
            if (dataSet == reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1)))
            {
                // начальный выбор набора данных
                // если доступно DcmMetaInfo то предпочитаем это в случае группы 0002
                if (tag.getGroup() == 0002)
                {
                    dataSet = (m_dmeta != nullptr) ? static_cast<DcmItem*>(m_dmeta)
                                                   : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
                }
                else
                {
                    dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
                }
                if (!dataSet)
                    return morNotFound;
            }

            if (dataSet->findAndGetElement(tag, element).bad() || element == NULL)
            {
                if (evr)
                {
                    while (it != endOfPath)
                    {
                        tag.set(it->getGroup(), it->getElement());
                        tag.setVR(it->getEVR());
                        it++;
                    }
                    if (tag.isUnknownVR())
                        tag.lookupVRinDictionary();
                    *evr = tag.getEVR();
                }
                return morNotFound;
            }

            if (evr)
                *evr = element->ident();

            if (element->ident() == EVR_SQ)
            {
                DcmSequenceOfItems* seq = NULL;
                seq = OFstatic_cast(DcmSequenceOfItems*, element);

                if (!seq)
                    return morNotFound;

                if (itemNo < 0 || itemNo >= static_cast<int>(seq->card()))
                    return morNotFound;

                dataSet = seq->getItem(static_cast<unsigned long>(itemNo));
                element = NULL;
            }
            else
            {
                dataSet = NULL;
            }
        }
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (item && curIndex)
    {
        if (item->len == 0)
            return morEmpty;

        if (asString)
        {
            long pos = path.nodes().back().getItemNo();

            if (!curIndex->getString(item, strRes, static_cast<int>(pos)))
                return morNotFound;

            return morString;
        }
        if (item->flags & DSI_FLAG_STRING)
        {
            strRes = curIndex->get_tag_string(item, "");

            return morString;
        }
        else if (item->flags & DSI_FLAG_INTEGER)
        {
            intRes = curIndex->get_tag_integer(item);

            return morInteger;
        }
        else if (item->flags & DSI_FLAG_DOUBLE)
        {
            dblRes = curIndex->get_tag_double(item);

            return morDouble;
        }
    }
    else
#endif
        if (element)
    {
        if (element->getLength() == 0)
            return morEmpty;

        OFCondition status;

        if (asString)
        {
            long pos = path.nodes().back().getItemNo();
            if (pos >= 0)
            {
                status = element->getOFString(strRes, static_cast<unsigned long>(pos));
            }
            else
            {
                status = element->getOFStringArray(strRes);
            }
            if (status.bad())
                return morNotFound;
            return morString;
        }

        long pos = path.nodes().back().getItemNo();
        switch (element->ident())
        {
            case EVR_UL:
            case EVR_up:
                Uint32 ul;
                status = element->getUint32(ul, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                intRes = OFstatic_cast(long int, ul);
                return morInteger;
            case EVR_SL:
                //            case EVR_IS:
                Sint32 sl;
                status = element->getSint32(sl, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                intRes = OFstatic_cast(long int, sl);
                return morInteger;
            case EVR_US:
            case EVR_xs:
            case EVR_lt:
                Uint16 us;
                status = element->getUint16(us, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                intRes = OFstatic_cast(long int, us);
                return morInteger;
            case EVR_SS:
                Sint16 ss;
                status = element->getSint16(ss, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                intRes = OFstatic_cast(long int, ss);
                return morInteger;
                //			case EVR_FO:
            case EVR_FL:
            case EVR_OF:
                Float32 fl;
                status = element->getFloat32(fl, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                dblRes = OFstatic_cast(double, fl);
                return morDouble;
            case EVR_FD:
                Float64 fld;
                status = element->getFloat64(fld, pos >= 0 ? static_cast<unsigned long>(pos) : 0);
                dblRes = OFstatic_cast(double, fld);
                return morDouble;
            default:
                if (pos >= 0)
                {
                    status = element->getOFString(strRes, static_cast<unsigned long>(pos));
                }
                else
                {
                    status = element->getOFStringArray(strRes);
                }
                if (status.bad())
                    return morNotFound;
                return morString;
        }
    }

    return morNotFound;
}

object::match_result object::getElement(
    const std::string& path, std::string& strRes, long int& intRes, double& dblRes, bool asString, DcmEVR* evr) const
{
    somi::dicom::Path int_path;

    if (int_path.parse(path, false).bad())
        return morNotFound;

    return getElement(int_path, strRes, intRes, dblRes, asString, evr);
}

OFCondition object::getElementAsString(std::string& r, const somi::dicom::Path& path, long pos) const
{
    if (path.empty())
        return EC_IllegalParameter;

    std::unique_ptr<element> e(getElement(path));
    if (!e)
        return EC_IllegalParameter;

    return e->getAsString(r, pos);
}

OFCondition object::getElementAsString(std::string& r, const DcmTag& tag, long pos) const
{
    somi::dicom::Path path;

    convertPath(tag, -1, path);

    return getElementAsString(r, path, pos);
}

OFCondition object::getElementAsStrings(std::vector<std::string>& r, const somi::dicom::Path& path) const
{
    r.clear();

    std::unique_ptr<element> e(getElement(path));
    if (!e)
        return EC_IllegalParameter;

    if (e->getEVR() == EVR_SQ)
        return EC_IllegalParameter;

    long vm = e->getVM();
    for (long i = 0; i < vm; i++)
    {
        std::string s;
        OFCondition cond = e->getAsString(s, i);
        if (cond.bad())
            return cond;
        r.emplace_back(std::move(s));
    }

    return EC_Normal;
}

OFCondition object::getElementAsStrings(std::vector<std::string>& r, const DcmTag& tag) const
{
    somi::dicom::Path path;

    convertPath(tag, -1, path);

    return getElementAsStrings(r, path);
}

OFCondition object::getElementAsStrings(std::vector<std::string>& r, const std::string& path) const
{
    somi::dicom::Path int_path;

    OFCondition cond = int_path.parse(path, false);
    if (cond.bad())
        return cond;

    return getElementAsStrings(r, int_path);
}

object::match_result object::getElement(
    const DcmTag& tag, long pos, std::string& strRes, long int& intRes, double& dblRes, bool asString) const
{
    OFCondition result;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    const somi::dsi::tag_item* item = NULL;
#endif
    DcmElement* element = NULL;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (!m_index && !m_dset && !m_dmeta && !m_item)
        return morNotFound;
#else
    if (!m_dset && !m_dmeta && !m_item)
        return morNotFound;
#endif
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        item = m_index->findTag((static_cast<unsigned int>(tag.getGroup()) << 16) | tag.getElement());
        if (!item)
            return morNotFound;

        if (dsiTagIsSubitem(item))
        {
            return morNotFound;
        }
    }
    else
#endif
    {
        DcmItem* dataSet = NULL;

        // начальный выбор набора данных
        // если доступно DcmMetaInfo то предпочитаем это в случае группы 0002
        if (tag.getGroup() == 0002)
        {
            dataSet = m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                         : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
        }
        else
        {
            dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
            ;
        }
        if (!dataSet)
            return morNotFound;

        if (dataSet->findAndGetElement(tag, element).bad() || element == NULL)
            return morNotFound;

        if (element->ident() == EVR_SQ)
            return morNotFound;
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (item)
    {
        if (item->len == 0)
            return morEmpty;

        if (asString)
        {
            if (!m_index->getString(item, strRes))
                return morNotFound;

            return morString;
        }
        if (item->flags & DSI_FLAG_STRING)
        {
            strRes = m_index->get_tag_string(item, "");

            return morString;
        }
        else if (item->flags & DSI_FLAG_INTEGER)
        {
            intRes = m_index->get_tag_integer(item);

            return morInteger;
        }
        else if (item->flags & DSI_FLAG_DOUBLE)
        {
            dblRes = m_index->get_tag_double(item);

            return morDouble;
        }
    }
    else
#endif
        if (element)
    {
        if (element->getLength() == 0)
            return morEmpty;

        OFCondition status;

        if (asString)
        {
            if (pos >= 0)
            {
                status = element->getOFString(strRes, static_cast<unsigned long>(pos));
            }
            else
            {
                status = element->getOFStringArray(strRes);
            }
            if (status.bad())
                return morNotFound;
            return morString;
        }

        switch (element->ident())
        {
            case EVR_UL:
            case EVR_up:
                Uint32 ul;
                status = element->getUint32(ul);
                intRes = OFstatic_cast(long int, ul);
                return morInteger;
            case EVR_SL:
                //            case EVR_IS:
                Sint32 sl;
                status = element->getSint32(sl);
                intRes = OFstatic_cast(long int, sl);
                return morInteger;
            case EVR_US:
            case EVR_xs:
            case EVR_lt:
                Uint16 us;
                status = element->getUint16(us);
                intRes = OFstatic_cast(long int, us);
                return morInteger;
            case EVR_SS:
                Sint16 ss;
                status = element->getSint16(ss);
                intRes = OFstatic_cast(long int, ss);
                return morInteger;
                //			case EVR_FO:
            case EVR_FL:
                Float32 fl;
                status = element->getFloat32(fl);
                dblRes = OFstatic_cast(double, fl);
                return morDouble;
            case EVR_FD:
                Float64 fld;
                status = element->getFloat64(fld);
                dblRes = OFstatic_cast(double, fld);
                return morDouble;
            default:
                status = element->getOFStringArray(strRes);
                if (status.bad())
                    return morNotFound;
                return morString;
        }
    }

    return morNotFound;
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
object::match_result object::getDsiNamedElement(
    const std::string& path, std::string& strRes, long int& intRes, double& dblRes, int64_t& llRes, bool asString) const
{
    if (!m_index)
        return morNotFound;

    const somi::dsi::node* dsi = m_index;

    size_t pos = (path.length() && path[0] == '@') ? 1 : 0, npos;

    while (dsi && (npos = path.find('.', pos)) != std::string::npos)
    {
        std::string name(path, pos, npos - pos);

        if (!name.length())
            return morNotFound;

        dsi = dsi->findSubStr(name);
        pos = npos + 1;
    }

    if (dsi && pos < path.length())
    {
        std::string name(path, pos);

        const somi::dsi::str_item* node = dsi->findStr(name);

        if (node)
        {
            if (asString)
            {
                if (!dsi->getString(node, strRes))
                    return morNotFound;

                return morString;
            }
            if (node->flags & DSI_FLAG_STRING)
            {
                strRes = dsi->get_str_string(node);

                return morString;
            }
            else if (node->flags & DSI_FLAG_INTEGER)
            {
                intRes = dsi->get_str_integer(node);

                return morInteger;
            }
            else if (node->flags & DSI_FLAG_DOUBLE)
            {
                dblRes = dsi->get_str_double(node);

                return morDouble;
            }
            else if (node->flags & DSI_FLAG_INT64)
            {
                llRes = dsi->getInt64(node, llRes);

                return morInt64;
            }
        }
    }

    return morNotFound;
}
#endif

// static method/helper
OFCondition object::setElement(
    DcmItem& item, const somi::dicom::Path& path, bool checkPrivateReservations, const std::string& strRes, DcmEVR evr)
{
    OFCondition result;
    DcmItem* dataSet = NULL;
    DcmElement* element = NULL;

    dataSet = reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1));

    auto it = path.nodes().begin();
    auto endOfPath = path.nodes().end();
    while (it != endOfPath)
    {
        element = NULL;

        if (!dataSet)
        {
            return EC_IllegalParameter;
        }

        // parse tag
        DcmTag tag(it->getGroup(), it->getElement(), it->getEVR());

        // parsing itemNo
        long itemNo = it->getItemNo();
        it++;

        // переданный EVR применим только к последнему элементу пути!
        if (it == endOfPath && evr != EVR_UNKNOWN)
        {
            tag.setVR(evr);
        }
        else
        {
            if (tag.isUnknownVR())
                tag.lookupVRinDictionary();
        }

        if (dataSet == reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1)))
        {
            dataSet = &item;
        }

        if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        {
            // private tags needs special handling, e. g. checking reservation
            if (tag.isPrivate() && checkPrivateReservations)
            {
                result = checkPrivateTagReservation(dataSet, tag);
                if (result.bad())
                {
                    if (tag.getGroup() == 0x7D73 && tag.getPrivateCreator().empty())
                    {
                        tag.setPrivateCreator("NS SOMI");
                    }
                    else
                        return result;

                    result = addPrivateTagReservation(dataSet, tag);
                    if (result.bad())
                        return result;

                    if (tag.isUnknownVR())
                        tag.lookupVRinDictionary();
                }
            }

            // trying to add new element
            element = nullptr;

            result = DcmItem::newDicomElementWithVR(element, tag);
            if (result.bad())
            {
                return result;
            }
            if (element == nullptr)
                return EC_MemoryExhausted;

            result = dataSet->insert(element, true);
            if (result.bad())
            {
                delete element;
                return result;
            }
            if (element->ident() == EVR_SQ)
            {
                DcmSequenceOfItems* seq = NULL;
                seq = OFstatic_cast(DcmSequenceOfItems*, element);

                // add at least one item
                DcmItem* subItem = new DcmItem();

                if (subItem)
                {
                    seq->insert(subItem);
                }
            }
        }

        if (element == nullptr)
            return EC_MemoryExhausted;

        if (element->ident() == EVR_SQ)
        {
            DcmSequenceOfItems* seq = NULL;
            seq = OFstatic_cast(DcmSequenceOfItems*, element);

            if (!seq)
            {
                return EC_IllegalParameter;
            }

            if (itemNo < 0)
            {
                // если финальный узел в пути - SQ и номер элемента не указан
                // считаем что вызов был сделан для создания SQ
                return EC_Normal;
            }

            while (itemNo >= static_cast<int>(seq->card()))
            {
                DcmItem* subItem = new DcmItem();

                if (subItem)
                {
                    seq->insert(subItem);
                }
                else
                    break;
            }

            dataSet = seq->getItem(static_cast<unsigned long>(itemNo));
        }
        else
        {
            dataSet = NULL;
        }
    }

    if (!element)
    {
        return EC_IllegalParameter;
    }

    OFCondition cond = EC_IllegalCall;

    switch (element->ident())
    {
        case EVR_OB:
        case EVR_UN:
        case EVR_ox:
            cond = element->putUint8Array(reinterpret_cast<const Uint8*>(strRes.c_str()), strRes.length());
            break;
        case EVR_OW:
            cond = element->putUint16Array(reinterpret_cast<const Uint16*>(strRes.c_str()), strRes.length() >> 1);
            break;
        case EVR_PixelData:
            cond = element->putUint8Array(reinterpret_cast<const Uint8*>(strRes.c_str()), strRes.length());
            break;
        case EVR_OverlayData:
            cond = element->putUint8Array(reinterpret_cast<const Uint8*>(strRes.c_str()), strRes.length());
            break;
        case EVR_SQ:
            // SQ был последним элементов пути и он был создан успешно
            cond = EC_Normal;
            break;
        default:
            cond = element->putString(strRes.c_str(), static_cast<Uint32>(strRes.length()));
    }

    if (cond.bad())
    {
        std::string temp_str;
        somi::strutil::format(temp_str,
            1024,
            "object::setElement %s [%s] [(%04x,%04x) %s %s]",
            cond.text(),
            strRes.c_str(),
            element->getGTag(),
            element->getETag(),
            DcmVR(element->getVR()).getValidVRName(),
            element->getTag().isPrivate() ? "private" : "standard");
        cond = makeOFCondition(OFM_somibase, EBaseCond_MatchObjectError, OF_error, temp_str.c_str());
    }

    return cond;
}

OFCondition object::setElement(
    const somi::dicom::Path& path, const std::string& strRes, DcmEVR evr, bool checkPrivateReservations)
{
    OFCondition result;
    DcmItem* dataSet = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::node* index = NULL;

    if (!m_dset && !m_dmeta && !m_index && !m_item)
        // now it supports only dicom data sets
        return EC_IllegalParameter;
#else
    if (!m_dset && !m_dmeta && !m_item)
        // now it supports only dicom data sets
        return EC_IllegalParameter;
#endif

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        index = m_index;

        auto it = path.nodes().begin();
        auto endOfPath = path.nodes().end();
        while (it != endOfPath)
        {
            if (!index)
                return EC_IllegalParameter;

            // parse tag
            DcmTag tag(it->getGroup(), it->getElement(), it->getEVR());

            if (tag.isPrivate())
            {
                if (!tag.isPrivateReservation() && tag.getGroup() == 0x7D73 && tag.getPrivateCreator().empty())
                    tag.setPrivateCreator("NS SOMI");
            }

            // запоминаем номер требуемого элемента SQ
            long itemNo = it->getItemNo();
            it++;

            unsigned int tagI = (static_cast<unsigned int>(tag.getGroup()) << 16) | tag.getElement();
            if (it != endOfPath)
            {
                // мы еще не в конце пути, проверяем наличие промежуточного узла
                somi::dsi::node* sub_index = index->findSubTag(tagI);
                if (sub_index)
                {
                    if (itemNo < 0)
                        // wildcards в этом методе не поддерживается
                        return EC_IllegalParameter;
                    // SQ есть, проверяем Item
                    somi::dsi::tag_item* sub_item = sub_index->get_tag(static_cast<unsigned int>(itemNo));
                    if (sub_item)
                    {
                        // Item найден проверяем его тип
                        sub_index = dsiTagItem2Object(sub_item);
                        if (!sub_index)
                            // Item есть но он не является набором тэгов! нарушение логической структуры
                            return EC_IllegalCall;
                    }
                    else
                    {
                        // дополняем SQ новым Item
                        sub_index = sub_index->addSubItem(static_cast<unsigned int>(itemNo));
                        if (!sub_index)
                            return EC_MemoryExhausted;
                    }
                    // все ок, можно идти на следующий узел
                    index = sub_index;
                    continue;
                }
            }

            // в данной точке мы оказались потому что текущего элемента пути в дереве нет

            // проверяем наличие информации о VR у искомого тэга
            if (it == endOfPath)
            {
                // переданный в параметрах EVR применим только к последнему элементу пути!
                if (evr != EVR_UNKNOWN)
                    tag.setVR(evr);
            }

            if (tag.isUnknownVR())
                tag.lookupVRinDictionary();

            if (it != endOfPath)
            {
                // промежуточный узел может быть только SQ
                if (tag.getEVR() != EVR_SQ)
                    return EC_IllegalParameter;

                // создаём промежуточный узел
                index = index->addSubItem(tagI, true, false);
                if (!index)
                    return EC_MemoryExhausted;
                if (itemNo < 0)
                    // wildcards в этом методе не поддерживается
                    return EC_IllegalParameter;
                index = index->addSubItem(static_cast<unsigned int>(itemNo));
                if (!index)
                    return EC_MemoryExhausted;
                continue;
            }

            // последний элемент пути
            if (tag.getEVR() == EVR_SQ)
            {
                index = index->addSubItem(tagI, true, false);
                if (!index)
                    return EC_MemoryExhausted;
                if (itemNo < 0)
                    // wildcards в этом методе не поддерживается
                    return EC_IllegalParameter;
                index = index->addSubItem(static_cast<unsigned int>(itemNo));
                if (!index)
                    return EC_MemoryExhausted;
            }
            else
            {
                DcmElement* element = nullptr;
                result = DcmItem::newDicomElementWithVR(element, tag);
                if (result.bad())
                    return result;
                result = element->putOFStringArray(strRes);
                if (result.bad())
                {
                    delete element;
                    return result;
                }
                result = index->addDcmElement(*element);
                delete element;
                if (result.bad())
                    return result;
            }
        }
        return EC_Normal;
    }
#endif

    auto it = path.nodes().begin();

    if (it == path.nodes().end())
        return EC_IllegalParameter;

    if (m_dmeta && (it->getGroup() == 2))
    {
        dataSet = m_dmeta;
    }
    else
    {
        dataSet = m_dset ? m_dset : m_item;
    }

    if (!dataSet)
        return EC_IllegalParameter;

    return setElement(
        *dataSet, path, checkPrivateReservations ? checkPrivateReservations : m_checkPrivateReservations, strRes, evr);
}

OFCondition object::setElement(std::string_view path, const std::string& value, DcmEVR evr, bool checkPrivateReservations)
{
    somi::dicom::Path int_path;

    OFCondition cond = int_path.parse(path, false);
    if (cond.bad())
        return cond;

    return setElement(int_path, value, evr, checkPrivateReservations);
}

OFCondition object::setElement(const DcmTag& tag, long pos, const std::string& value, DcmEVR evr, bool checkPrivateReservations)
{
    somi::dicom::Path pathInt;

    convertPath(tag, pos, pathInt);

    return setElement(pathInt, value, evr, checkPrivateReservations);
}

OFCondition object::setPixelData(
    const somi::dicom::Path& path, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr)
{
    OFCondition result;
    DcmItem* dataSet = NULL;
    DcmElement* element = NULL;

    if (!m_dset && !m_dmeta)
        // now it supports only dicom data sets
        return EC_IllegalParameter;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // not necessary for dsi tree
        return EC_IllegalCall;
    }
#endif
    auto it = path.nodes().begin();
    auto endOfPath = path.nodes().end();

    if (it == path.nodes().end())
        return EC_IllegalParameter;

    DcmXfer xfer(trsyn);

    if (m_dmeta && (it->getGroup() == 2))
    {
        dataSet = m_dmeta;
    }
    else
    {
        dataSet = m_dset;
    }

    if (!dataSet)
        return EC_IllegalParameter;

    while (it != endOfPath)
    {
        element = NULL;

        if (!dataSet)
        {
            return EC_IllegalParameter;
        }

        // parse tag
        DcmTag tag(it->getGroup(), it->getElement(), it->getEVR());
        if (tag.isUnknownVR())
            tag.lookupVRinDictionary();

        // parsing itemNo
        long itemNo = it->getItemNo();
        it++;

        tag.getEVR();

        if (dataSet->findAndGetElement(tag, element).bad() || element == NULL)
        {
            // trying to add new element

            // private tags needs special handling, e. g. checking reservation
            if (tag.isPrivate() /*&& checkPrivateReservations*/)
            {
                result = checkPrivateTagReservation(dataSet, tag);
                if (result.bad())
                {
                    if (tag.getGroup() == 0x7D73)
                    {
                        tag.setPrivateCreator("NS SOMI");
                        result = addPrivateTagReservation(dataSet, tag);
                        if (result.bad())
                            return result;
                        if (tag.isUnknownVR())
                            tag.lookupVRinDictionary();
                    }
                    else
                        return result;
                }
            }

            if (tag == DCM_PixelData)
            {
                if (xfer.isPixelDataCompressed())
                {
                    DcmPixelSequence* pixelSequence = NULL;
                    DcmPixelItem* offsetTable = NULL;

                    pixelSequence = new DcmPixelSequence(DCM_PixelSequenceTag);
                    offsetTable = new DcmPixelItem(DCM_PixelItemTag);

                    OFCondition cond = pixelSequence->insert(offsetTable);

                    if (cond.bad())
                    {
                        delete offsetTable;
                        offsetTable = NULL;
                        delete pixelSequence;
                        pixelSequence = NULL;
                        return cond;
                    }

                    DcmOffsetList dummyList;
                    cond = pixelSequence->storeCompressedFrame(dummyList, OFreinterpret_cast(Uint8*, pixData), length, 0);

                    if (cond.bad())
                    {
                        delete pixelSequence;
                        pixelSequence = NULL;
                        return cond;
                    }

                    DcmPixelData* pixelData = new DcmPixelData(DCM_PixelData);
                    if (pixelData == NULL)
                    {
                        delete pixelSequence;
                        pixelSequence = NULL;
                        return EC_MemoryExhausted;
                    }
                    /* tell pixel data element that this is the original presentation of the pixel data
                     * pixel data and how it compressed
                     */
                    pixelData->putOriginalRepresentation(trsyn, NULL, pixelSequence);
                    cond = dataSet->insert(pixelData);
                    if (cond.bad())
                    {
                        delete pixelData;
                        pixelData = NULL;  // also deletes contained pixel sequence
                        return cond;
                    }

                    element = NULL;
                    dataSet = NULL;

                    continue;
                }
                else
                {
                    DcmPixelData* pixelData = new DcmPixelData(tag);

                    // not sure about this, check it later, taken from dump2dcm.cc
                    //                    pixelData->setNonEncapsulationFlag(true);

                    element = pixelData;
                    if (evr == EVR_OB || evr == EVR_OW)
                        element->setVR(evr);

                    if (element->getVR() == EVR_OB)
                    {
                        element->putUint8Array(OFstatic_cast(Uint8*, pixData), length);
                    }
                    else if (element->getVR() == EVR_OW)
                    {
                        element->putUint16Array(OFstatic_cast(Uint16*, pixData), length >> 1);
                    }
                }
            }
            else
            {
                element = NULL;
                DcmItem::newDicomElementWithVR(element, tag);
            }

            if (!element)
            {
                return EC_IllegalParameter;
            }

            result = dataSet->insert(element, true);
            if (result.bad())
            {
                delete element;
                return result;
            }
            if (element->ident() == EVR_SQ)
            {
                DcmSequenceOfItems* seq = NULL;
                seq = OFstatic_cast(DcmSequenceOfItems*, element);

                // add at least one item
                DcmItem* subItem = new DcmItem();

                if (subItem)
                {
                    seq->insert(subItem);
                }
            }
        }

        if (element->ident() == EVR_SQ)
        {
            DcmSequenceOfItems* seq = NULL;
            seq = OFstatic_cast(DcmSequenceOfItems*, element);

            if (!seq)
            {
                return EC_IllegalParameter;
            }

            //                if (itemNo<0 || itemNo >= (int) seq->card())
            if (itemNo < 0)
                return EC_IllegalParameter;

            while (itemNo >= static_cast<int>(seq->card()))
            {
                DcmItem* subItem = new DcmItem();

                if (subItem)
                {
                    seq->insert(subItem);
                }
                else
                    break;
            }

            dataSet = seq->getItem(static_cast<unsigned long>(itemNo));
        }
        else
        {
            dataSet = NULL;
        }
    }

    if (m_dff)
    {
        m_dff->getDataset()->updateOriginalXfer();
    }
    else if (m_dset)
    {
        m_dset->updateOriginalXfer();
    }

    return EC_Normal;
}

OFCondition object::setPixelData(const std::string& path, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr)
{
    somi::dicom::Path pathInt;

    OFCondition cond = pathInt.parse(path, false);
    if (cond.bad())
        return cond;

    return setPixelData(pathInt, pixData, length, trsyn, evr);
}

OFCondition object::removeElement(unsigned long num, DcmObject** removedElement)
{
    DcmItem* dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
    if (!dataSet)
        // now it supports only dicom data sets
        return EC_IllegalCall;

    DcmElement* e = dataSet->remove(num);
    if (!e)
        return EC_IllegalParameter;

    if (removedElement)
    {
        // now caller is responsible for *removedElement freeing
        *removedElement = e;
    }
    else
        delete e;

    return EC_Normal;
}

OFCondition object::removeElement(const somi::dicom::Path& path, DcmObject** removedElement) const
{
    DcmTag tag;
    OFCondition result;
    DcmItem* dataSet = NULL;
    DcmElement* element = NULL;

    if (!m_dset && !m_dmeta && !m_item)
        // now it supports only dicom data sets
        return EC_IllegalCall;

    dataSet = reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1));

    auto it = path.nodes().begin();
    auto endOfPath = path.nodes().end();
    while (it != endOfPath)
    {
        element = NULL;

        if (!dataSet)
            return EC_IllegalParameter;

        if (!it->isSingleTag())
            return EC_NotYetImplemented;

        // parse tag
        tag.set(it->getGroup(), it->getElement());
        tag.setVR(it->getEVR());
        if (tag.isUnknownVR())
            tag.lookupVRinDictionary();

        // parsing itemNo
        long itemNo = it->getItemNo();
        it++;

        if (dataSet == reinterpret_cast<DcmItem*>(static_cast<std::uintptr_t>(-1)))
        {
            // начальный выбор набора данных
            // если доступно DcmMetaInfo то предпочитаем это в случае группы 0002
            if (tag.getGroup() == 0002)
            {
                dataSet = (m_dmeta != nullptr) ? static_cast<DcmItem*>(m_dmeta)
                                               : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
            }
            else
            {
                dataSet = (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
            }
            if (!dataSet)
                return EC_IllegalParameter;
        }

        result = dataSet->findAndGetElement(tag, element);
        if (result.bad())
        {
            return result;
        }

        if (it == endOfPath)
        {
            if (itemNo >= 0)
            {
                if (element && element->ident() == EVR_SQ)
                {
                    // для секвенций позволяем удаление Item по номеру

                    DcmSequenceOfItems* seq = NULL;
                    seq = OFstatic_cast(DcmSequenceOfItems*, element);

                    if (!seq)
                        return EC_IllegalParameter;

                    if (itemNo >= static_cast<int>(seq->card()))
                        return EC_TagNotFound;

                    DcmItem* item = seq->remove(static_cast<unsigned long>(itemNo));
                    if (!item)
                        return EC_TagNotFound;

                    if (removedElement)
                    {
                        // now caller is responsible for *removedElement freeing
                        *removedElement = item;
                    }
                    else
                        delete item;

                    return EC_Normal;
                }
            }

            element = dataSet->remove(tag);

            if (element)
            {
                if (removedElement)
                {
                    // now caller is responsible for *removedElement freeing
                    *removedElement = element;
                }
                else
                    delete element;

                return EC_Normal;
            }
            return EC_IllegalParameter;
        }

        if (element->ident() == EVR_SQ)
        {
            DcmSequenceOfItems* seq = NULL;
            seq = OFstatic_cast(DcmSequenceOfItems*, element);

            if (!seq)
                return EC_IllegalParameter;

            if (itemNo < 0 || itemNo >= static_cast<int>(seq->card()))
                return EC_IllegalParameter;

            dataSet = seq->getItem(static_cast<unsigned long>(itemNo));
        }
        else
        {
            dataSet = NULL;
        }
    }

    return EC_IllegalCall;
}

OFCondition object::removeElement(const std::string& path, DcmObject** removedElement) const
{
    somi::dicom::Path int_path;

    OFCondition cond = int_path.parse(path, false);

    if (cond.bad())
        return cond;

    return removeElement(int_path, removedElement);
}

void object::convertPath(const DcmTag& tag, long pos, somi::dicom::Path& pathInt)
{
    pathInt.nodes().emplace_back(tag.getGroup(), tag.getElement(), tag.getEVR(), pos);
}

bool object::writeXML(std::string fileName) const
{
    if (!m_dset && !m_dmeta && !m_item)
        return false;

    if (!fileName.length())
        return false;

    STD_NAMESPACE ofstream stream(fileName);

    if (stream.good())
    {
        std::string encString = "UTF-8";

        stream << "<?xml version=\"1.0\"";
        /* optional character set */
        stream << " encoding=\"" << encString << "\"";
        stream << "?>" << OFendl;

        stream << "<file-format>" << OFendl;

        if (m_item)
        {
            if (m_item->writeXML(stream).bad())
            {
                return false;
            }
        }
        else
        {
            if (m_dmeta && m_dmeta->writeXML(stream).bad())
            {
                return false;
            }

            if (m_dset && m_dset->writeXML(stream).bad())
            {
                return false;
            }
        }
        stream << "</file-format>" << OFendl;
    }
    else
        return false;

    return true;
}

OFCondition object::writeDicom(std::string fileName, bool skipPixels) const
{
    if (!fileName.length())
        return EC_IllegalParameter;

    if (m_dff)
    {
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (skipPixels)
        {
            somi::dsi::node* dsi = getDSI(true);
            OFCondition cond = EC_CorruptedData;

            if (dsi)
            {
                DcmFileFormat* dfile = new DcmFileFormat();

                // force dataset transfer syntax to lex
                dsi->add(0x00020010, "1.2.840.10008.1.2.1");

                if (dsi->copyToDcmFile(dfile).good())
                {
                    cond = dfile->saveFile(fileName, EXS_LittleEndianExplicit, EET_ExplicitLength);
                }
                delete dfile;
                delete dsi;
            }

            if (cond.good())
                return cond;
        }
#endif
        return m_dff->saveFile(fileName, m_dff->getDataset()->getCurrentXfer(), EET_ExplicitLength);
    }
    else if (m_dset)
    {
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
        if (skipPixels)
        {
            somi::dsi::node* dsi = getDSI(true);
            OFCondition cond = EC_CorruptedData;

            if (dsi)
            {
                DcmFileFormat* dfile = new DcmFileFormat();

                // force dataset transfer syntax to lex
                dsi->add(0x00020010, "1.2.840.10008.1.2.1");

                if (dsi->copyToDcmFile(dfile).good())
                {
                    cond = dfile->saveFile(fileName, EXS_LittleEndianExplicit, EET_ExplicitLength);
                }
                delete dfile;
                delete dsi;
            }

            if (cond.good())
                return cond;
        }
#endif
        return m_dset->saveFile(fileName, m_dset->getCurrentXfer(), EET_ExplicitLength);
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_index)
    {
        DcmFileFormat* dfile = new DcmFileFormat();

        OFCondition cond = m_index->copyToDcmFile(dfile);
        if (cond.good())
        {
            cond = dfile->saveFile(fileName, EXS_LittleEndianExplicit, EET_ExplicitLength);
        }
        delete dfile;
        return cond;
    }
#endif
    return EC_IllegalCall;
}

OFCondition object::writeDicomWithCurrentTransferSyntax(std::string fileName) const
{
    if (!fileName.length())
        return EC_IllegalParameter;

    if ((m_dff) && (m_dff->getDataset() != NULL))
    {
        return m_dff->saveFile(fileName, m_dff->getDataset()->getCurrentXfer());
    }
    else if (m_dset)
    {
        return m_dset->saveFile(fileName, m_dset->getCurrentXfer());
    }

    return writeDicom(fileName, false);
}

OFCondition object::readDicom(std::string fileName, bool loadAllDataIntoMemory)
{
    if (fileName.empty())
        return EC_IllegalParameter;

    DcmFileFormat* dfile = new DcmFileFormat();

    OFCondition cond = dfile->loadFile(fileName, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);

    if (cond.bad())
    {
        delete dfile;
        return cond;
    }

    if (loadAllDataIntoMemory)
    {
        cond = dfile->loadAllDataIntoMemory();
        if (cond.bad())
        {
            delete dfile;
            return cond;
        }
    }

    free();

    m_dff = dfile;
    m_dset = dfile->getDataset();
    m_dmeta = dfile->getMetaInfo();

    m_freeDataAtExit = true;

    return cond;
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
somi::dsi::node* object::getDSI(bool create) const
{
    if (!create)
    {
        if (m_index)
            return m_index;

        return NULL;
    }

    if (m_index)
        return new somi::dsi::node(*m_index);

    if (!m_dset && !m_item)
        return nullptr;

    somi::dsi::node* dsi = new somi::dsi::node();

    dsi->createFromDataset(m_dset ? m_dset : m_item);
    if (m_dmeta)
    {
        dsi->addFromDataset(m_dmeta);
    }

    return dsi;
}
#endif

std::string object::toString() const
{
    std::string r;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
        r = m_index->toString();
#endif

    if (m_dset || m_dmeta)
    {
        std::ostringstream stream;

        if (m_dmeta)
            m_dmeta->print(stream, DCMTypes::PF_shortenLongTagValues);

        if (m_dset)
            m_dset->print(stream, DCMTypes::PF_shortenLongTagValues);

        r.append(stream.str().c_str());
    }
    else if (m_item)
    {
        std::ostringstream stream;

        m_item->print(stream, DCMTypes::PF_shortenLongTagValues);

        r.append(stream.str().c_str());
    }

    return r;
}

// match_result object::getElements(const DcmTag& tag, element& *list, int size) const
//{
// }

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
    // Get xx from given element number yzxx, groups stays the same
    elemNo >>= 8;
    reservationTag.setGroup(privateKey.getGroup());
    reservationTag.setElement(elemNo);
    return reservationTag;
}

static OFCondition checkPrivateTagReservation(DcmItem* item /* in */, DcmTag& tag /* in/out */)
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
            std::string msg("Invalid path: No private reservation found for tag: ");
            msg += tag.toString();
            return makeOFCondition(OFM_dcmdata, 25, OF_error, msg.c_str());
        }
        else
        {
            // set private creator for new element
            std::string privCreator;
            result = item->findAndGetOFString(reservationKey, privCreator);
            if (result.bad() || (privCreator.empty()))
            {
                privCreator = "Invalid or empty private creator tag: ";
                privCreator += reservationKey.toString();
                return makeOFCondition(OFM_dcmdata, 25, OF_error, privCreator.c_str());
            }
            // tell tag that its private creator and VR
            tag.setPrivateCreator(privCreator.c_str());
            tag.lookupVRinDictionary();  // not done automatically when saving
        }
    }
    return EC_Normal;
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

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
element::element(somi::dsi::node* obj, somi::dsi::tag_item* e)
{
    m_elem = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_obj = obj;
    m_tag_item = e;
    m_str_item = NULL;
#endif
}

element::element(somi::dsi::node* obj, somi::dsi::str_item* e)
{
    m_elem = NULL;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_obj = obj;
    m_str_item = e;
    m_tag_item = NULL;
#endif
}
#endif

element::element(DcmElement* e)
{
    m_elem = e;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_obj = NULL;
    m_str_item = NULL;
    m_tag_item = NULL;
#endif
}

bool element::isLeaf() const
{
    if (m_elem)
    {
        return m_elem->isLeaf();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_str_item)
        {
            return !dsiStrIsSubitem(m_str_item);
        }
        else if (m_tag_item)
        {
            return !dsiTagIsSubitem(m_tag_item);
        }
    }
#endif
    return false;
}

std::string element::getName() const
{
    if (m_elem)
    {
        char buf[128];

        sprintf(buf, "(%04x,%04x)", m_elem->getGTag(), m_elem->getETag() & 0xffff);
        return buf;
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_str_item)
        {
            auto name = m_obj->get_str_name(m_str_item);
            if (!name.empty())
                return std::string{ name };
        }
        else if (m_tag_item)
        {
            char buf[128];

            sprintf(buf, "(%04x,%04x)", (m_tag_item->name >> 16) & 0xffff, m_tag_item->name & 0xffff);
            return buf;
        }
    }
#endif

    return "";
}

OFCondition element::getAsBytes(std::string& data, long pos) const
{
    data.clear();

    if (m_elem)
    {
        if (m_elem->getLength() == 0)
            return EC_Normal;

        OFCondition status;

        switch (m_elem->ident())
        {
            case EVR_UN:
            case EVR_OB:
            case EVR_ox:
            {
                Uint8* bArray;
                status = m_elem->getUint8Array(bArray);
                if (status.bad())
                    return status;
                data.assign(reinterpret_cast<const char*>(bArray), m_elem->getLength());
            }
            break;
            case EVR_OW:
            {
                Uint16* wArray;
                status = m_elem->getUint16Array(wArray);
                if (status.bad())
                    return status;
                data.assign(reinterpret_cast<const char*>(wArray), m_elem->getLength());
            }
            break;
            default:
                if (pos < 0)
                {
                    status = m_elem->getOFStringArray(data);
                }
                else
                {
                    status = m_elem->getOFString(data, static_cast<unsigned long>(pos));
                }
                return status;
        }
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_str_item)
        {
            if (!m_obj->getString(m_str_item, data, static_cast<int>(pos)))
                return EC_TagNotFound;
        }
        else if (m_tag_item)
        {
            if (!m_obj->getString(m_tag_item, data, static_cast<int>(pos)))
                return EC_TagNotFound;
        }
    }
#endif
    return EC_Normal;
}

OFCondition element::getAsString(std::string& str, long pos) const
{
    if (m_elem)
    {
        if (pos < 0)
        {
            return m_elem->getOFStringArray(str);
        }
        return m_elem->getOFString(str, static_cast<unsigned long>(pos));
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_str_item)
        {
            m_obj->getString(m_str_item, str, static_cast<int>(pos));
        }
        else if (m_tag_item)
        {
            m_obj->getString(m_tag_item, str, static_cast<int>(pos));
        }
    }
#endif
    return EC_Normal;
}

DcmEVR element::getEVR() const
{
    DcmEVR evr = EVR_UNKNOWN;
    if (m_elem)
    {
        evr = m_elem->getVR();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            evr = m_obj->get_tag_evr(m_tag_item);
            if (evr == EVR_UNKNOWN)
            {
                DcmTag tag = getTag();
                if (tag.isUnknownVR())
                    tag.lookupVRinDictionary();
                evr = tag.getEVR();
            }
        }
    }
#endif

    return evr;
}

DcmVR element::getVR() const
{
    return DcmVR(getEVR());
}

DcmTag element::getTag() const
{
    DcmTag tag;
    if (m_elem)
    {
        tag = m_elem->getTag();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            tag.set(static_cast<uint16_t>(m_tag_item->name >> 16) & 0xffff, m_tag_item->name & 0xffff);
        }
    }
#endif

    return tag;
}

unsigned int element::getVM() const
{
    unsigned int vm = 0;

    if (m_elem)
    {
        vm = static_cast<unsigned int>(m_elem->getVM());
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            vm = m_tag_item->multiplicy;
        }
        else if (m_str_item)
        {
            vm = 1;
        }
    }
#endif
    return vm;
}

Uint16 element::getGTag() const
{
    Uint16 v = 0;

    if (m_elem)
    {
        v = m_elem->getGTag();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            v = static_cast<uint16_t>(m_tag_item->name >> 16) & 0xffff;
        }
    }
#endif
    return v;
}

Uint16 element::getETag() const
{
    Uint16 v = 0;

    if (m_elem)
    {
        v = m_elem->getETag();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            v = m_tag_item->name & 0xffff;
        }
    }
#endif
    return v;
}

Uint32 element::getLength() const
{
    Uint32 l = 0;
    if (m_elem)
    {
        l = m_elem->getLength();
    }
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    else if (m_obj)
    {
        if (m_tag_item)
        {
            l = m_tag_item->len;
        }
        else if (m_str_item)
        {
            l = m_str_item->len;
        }
    }
#endif
    return l;
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
somi::dsi::node* element::getDsiTagOwner() const
{
    return m_obj;
}

somi::dsi::node* element::getDsiSubTag() const
{
    if (!m_obj || !m_tag_item)
        return NULL;

    if (dsiTagIsSubitem(m_tag_item))
    {
        return dsiTagItem2Object(m_tag_item);
    }

    return NULL;
}

somi::dsi::tag_item* element::getDsiTag() const
{
    if (!m_obj || !m_tag_item)
        return NULL;

    return m_tag_item;
}
#endif

DcmElement* element::getElement() const
{
    return m_elem;
}

}
}
