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

                    m_dff = nullptr;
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
        m_index = nullptr;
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

DcmItem* object::getDataset(const somi::dicom::PathNode& node) const
{
    if (node.getGroup() == 0002)
    {
        return m_dmeta != nullptr ? static_cast<DcmItem*>(m_dmeta)
                                  : ((m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item);
    }
    return (m_dset != nullptr) ? static_cast<DcmItem*>(m_dset) : m_item;
}

OFCondition object::iterate_rw(
    somi::dicom::Path& path, size_t cur_pos, const std::function<bool(const somi::dicom::Path& path, object& dataset)>& func)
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

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // берём ссылку на набор данных искомого узла
        somi::dsi::node* index
            = m_index->findSubTag((static_cast<unsigned int>(cur_node.getGroup()) << 16) | cur_node.getElement());

        if (!index)
        {
            // создаём
            index = m_index->setArray(
                (static_cast<unsigned int>(cur_node.getGroup()) << 16) | cur_node.getElement(), true, 256, 256);
            if (!index)
                return EC_MemoryExhausted;
        }

        if (!index->isArray())
            // секвенция должна быть типа Array
            return EC_IllegalCall;

        // секвенция в dsi устроена как массив узлов с индексами 0..(size-1)
        if (cur_node.getItemNo() >= 0)
        {
            // указан номер элемента
            unsigned int itemNo = static_cast<unsigned int>(cur_node.getItemNo());
            // если элемента нет
            if (itemNo >= index->get_num_tags())
            {
                // дополняем SQ новым(и) Item
                while (itemNo >= index->get_num_tags())
                {
                    if (!index->insertMap(index->get_num_tags(), true, 256, 256, 256))
                        return EC_MemoryExhausted;
                }
            }
            somi::dsi::node* sub_item = somi::dsi::itemToNode(index->get_tag(itemNo));
            // если элемента нет - не проблема
            if (!sub_item)
                return EC_Normal;

            if (!sub_item->isMap())
                // item должен быть типа Map
                return EC_IllegalCall;

            // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
            return somi::data::object(sub_item, nullptr, false).iterate_rw(path, cur_pos + 1, func);
        }

        // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
        unsigned int num_items = index->get_num_tags();
        bool next_step_last = (cur_pos + 1) == (path_size - 1);
        if (num_items > 0)
        {
            for (unsigned int i = num_items; i != 0; --i)
            {
                somi::dsi::node* sub_item = somi::dsi::itemToNode(index->get_tag(i - 1));
                if (!sub_item)
                    return EC_IllegalCall;
                cur_node.setItemNo(i - 1);
                // создаём экземпляр посредника к данным связанного с элементом
                somi::data::object loop_node(sub_item, nullptr, false);
                if (next_step_last)
                {
                    // будет последний элемент пути
                    if (!func(path, loop_node))
                        // функтор прервал итерацию
                        return EC_Normal;
                }
                else
                {
                    // уходим на следующий уровень итерации пути
                    OFCondition cond = loop_node.iterate_rw(path, cur_pos + 1, func);
                    if (cond.bad())
                        return cond;
                }
            }
        }
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = getDataset(cur_node);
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
        // успокаиваем анализатор кода
        if (!element)
            return EC_MemoryExhausted;
        if (element->ident() != EVR_SQ)
        {
            // тип элемента не соответствует типу элемента пути
            return EC_IllegalParameter;
        }

        cond = dataSet->insert(element, true);
        if (cond.bad())
        {
            delete element;
            return cond;
        }
    }
    else
    {
        // успокаиваем анализатор кода
        if (!element)
            return EC_MemoryExhausted;
        if (element->ident() != EVR_SQ)
        {
            // тип элемента не соответствует типу элемента пути
            return EC_IllegalParameter;
        }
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
        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        return somi::data::object(sub_item, false).iterate_rw(path, cur_pos + 1, func);
    }

    // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
    unsigned long num_items = seq->card();
    bool next_step_last = (cur_pos + 1) == (path_size - 1);
    for (unsigned long i = num_items; i != 0; --i)
    {
        DcmItem* sub_item = seq->getItem(i - 1);
        // если элемента нет - не проблема
        if (!sub_item)
            return EC_Normal;
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_item)
            return EC_Normal;
        cur_node.setItemNo(i - 1);
        // создаём экземпляр посредника к данным связанного с элементом
        somi::data::object loop_node(sub_item, false);
        if (next_step_last)
        {
            // будет последний элемент пути
            if (!func(path, loop_node))
                // функтор прервал итерацию
                return EC_Normal;
        }
        else
        {
            // уходим на следующий уровень итерации пути
            cond = loop_node.iterate_rw(path, cur_pos + 1, func);
            if (cond.bad())
                return cond;
        }
    }
    return EC_Normal;
}

OFCondition object::iterate_ro(somi::dicom::Path& path,
    size_t cur_pos,
    const std::function<bool(const somi::dicom::Path& path, const object& dataset)>& func) const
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

        if (!index->isArray())
            // секвенция должна быть типа Array
            return EC_IllegalCall;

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
            somi::dsi::node* sub_item = somi::dsi::itemToNode(index->get_tag(itemNo_));
            // если элемента нет - не проблема
            if (!sub_item)
                return EC_Normal;
            // создаём экземпляр посредника к данным связанного с элементом и уходим на следующий уровень итерации пути
            return somi::data::object(sub_item, nullptr, false).iterate_ro(path, cur_pos + 1, func);
        }

        // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
        unsigned int num_items = index->get_num_tags();
        bool next_step_last = (cur_pos + 1) == (path_size - 1);
        for (unsigned int i = 0; i < num_items; ++i)
        {
            somi::dsi::node* sub_item = somi::dsi::itemToNode(index->get_tag(i));
            if (!sub_item)
                return EC_IllegalCall;
            cur_node.setItemNo(i);
            // создаём экземпляр посредника к данным связанного с элементом
            somi::data::object loop_node(sub_item, nullptr, false);
            if (next_step_last)
            {
                // будет последний элемент пути
                if (!func(path, loop_node))
                    // функтор прервал итерацию
                    return EC_Normal;
            }
            else
            {
                // уходим на следующий уровень итерации пути
                OFCondition cond = loop_node.iterate_ro(path, cur_pos + 1, func);
                if (cond.bad())
                    return cond;
            }
        }
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = getDataset(cur_node);
    if (!dataSet)
        return EC_IllegalCall;

    DcmElement* element = nullptr;
    DcmTag tag(cur_node.getGroup(), cur_node.getElement(), cur_node.getPrivCreator());

    OFCondition cond = dataSet->findAndGetElement(tag, element);

    // узла нет
    if (cond.bad() || !element)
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
        // создаём экземпляр посредника связанного с элементом и уходим на следующий уровень итерации пути
        return somi::data::object(sub_item, false).iterate_ro(path, cur_pos + 1, func);
    }

    // itemNo отрицательный, это указывает на wildcard (*), то есть нам нужно перебрать все элементы
    unsigned long num_items = seq->card();
    bool next_step_last = (cur_pos + 1) == (path_size - 1);
    for (unsigned long i = 0; i < num_items; ++i)
    {
        DcmItem* sub_item = seq->getItem(i);
        // если элемента нет - не проблема
        if (!sub_item)
            return EC_Normal;
        // если не последовательность, выходим
        if (sub_item->ident() != EVR_item)
            return EC_Normal;
        cur_node.setItemNo(i);

        // создаём экземпляр посредника к данным связанного с элементом
        somi::data::object loop_node(sub_item, false);
        if (next_step_last)
        {
            // будет последний элемент пути
            if (!func(path, loop_node))
                // функтор прервал итерацию
                return EC_Normal;
        }
        else
        {
            // уходим на следующий уровень итерации пути
            cond = loop_node.iterate_ro(path, cur_pos + 1, func);
            if (cond.bad())
                return cond;
        }
    }
    return EC_Normal;
}

bool object::checkExists(const somi::dicom::Path& path) const
{
    if (path.nodes().empty())
        return false;

    if (path.nodes().size() == 1)
        return checkExists(path.nodes().front());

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
            return false;
        });
    return r;
}

bool object::checkExists(const DcmTag& tag) const
{
    return checkExists(somi::dicom::PathNode(tag));
}

bool object::checkExists(const somi::dicom::PathNode& node) const
{
    if (!node.isSingleTag())
        return false;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // данные основаны ны dsi
        // ищем искомый элемент
        somi::dsi::tag_item* tag = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!tag)
            // отсутствует
            return false;
        if (isArray(tag))
        {
            // искомый элемент есть последовательность
            const somi::dsi::node* item = somi::dsi::itemToNode(tag);
            if (node.getItemNo() < 0)
                // да, SQ существует
                return true;
            // если указан itemNo >= 0 - проверяем по этому индексу наличие под-элемента SQ
            unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
            return item->get_tag(itemNo) != nullptr;
        }
        if (node.getItemNo() < 0)
            // да, элемент существует
            return true;
        // если указан itemNo >= 0 - смотрим есть ли в наличии ячейка с индексом itemNo
        unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
        // проверяем VM > itemNo
        return tag->multiplicy > itemNo;
    }
#endif

    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return false;

    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return false;

    DcmElement* element = nullptr;
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        return false;

    if (element->ident() == EVR_SQ)
    {
        // искомый элемент есть последовательность
        if (node.getItemNo() < 0)
            // да, SQ существует
            return true;
        // если указан itemNo >= 0 - проверяем по этому индексу наличие под-элемента SQ
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);
        unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
        return seq->getItem(itemNo) != nullptr;
    }

    if (node.getItemNo() < 0)
        // да, элемент существует
        return true;
    // если указан itemNo >= 0 - смотрим есть ли в наличии ячейка с индексом itemNo
    unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
    // проверяем VM > itemNo
    return element->getNumberOfValues() > itemNo;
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

    if (path.nodes().size() == 1)
        return getNumElements(path.nodes().front());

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
            return false;
        });
    return r;
}

unsigned long object::getNumElements(const somi::dicom::PathNode& node) const
{
    if (!node.isSingleTag())
        return 0;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // данные основаны на dsi
        // ищем искомый элемент
        somi::dsi::tag_item* item = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!item)
            // элемента нет
            return 0;

        if (isArray(item))
        {
            // для последовательности вычисляем её длину
            // либо длину одного из под-элементов адресованных через itemNo
            const somi::dsi::node* sub_item = somi::dsi::itemToNode(item);
            if (!sub_item)
                return 0;
            if (node.getItemNo() < 0)
                return sub_item->get_num_tags();
            unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
            sub_item = somi::dsi::itemToNode(sub_item->get_tag(itemNo));
            if (!sub_item)
                return 0;
            return sub_item->get_num_tags();
        }

        // для обычного элемента возвращаем VM
        return item->multiplicy;
    }
#endif

    // проверяем наличие данных
    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return 0;

    // данные основаны на прямом доступе к DICOM

    DcmTag tag;
    // подготавливаем DcmTag
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return 0;

    DcmElement* element = nullptr;
    // ищем искомый элемент
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        // отсутствует
        return 0;

    if (element->ident() == EVR_SQ)
    {
        // элемент есть последовательность наборов данных
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);
        // указан номер набора ?
        if (node.getItemNo() < 0)
            // нет, возвращаем количество наборов
            return static_cast<unsigned int>(seq->card());
        // если индекс набора указан возвращаем его размерность
        unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
        DcmItem* sub_item = seq->getItem(itemNo);
        if (!sub_item)
            return 0;
        return sub_item->card();
    }
    // для обычного элемента возвращаем VM
    return element->getVM();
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
        const char* instanceUID = nullptr;
        if (m_dset->findAndGetString(DCM_SOPInstanceUID, instanceUID).good() && instanceUID != nullptr)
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
        const char* instanceUID = nullptr;
        if (m_dset->findAndGetString(DCM_SeriesInstanceUID, instanceUID).good() && instanceUID != nullptr)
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
        if (m_item->findAndGetString(DCM_SeriesInstanceUID, instanceUID).good() && instanceUID != nullptr)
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
        const char* instanceUID = nullptr;
        if (m_dset->findAndGetString(DCM_StudyInstanceUID, instanceUID).good() && instanceUID != nullptr)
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
        if (m_item->findAndGetString(DCM_StudyInstanceUID, instanceUID).good() && instanceUID != nullptr)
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
        if (!item)
            return {};
        return std::make_unique<element>(m_index, item);
    }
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

std::unique_ptr<element> object::getElement(const somi::dicom::PathNode& node) const
{
    if (!node.isSingleTag())
        return nullptr;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // данные основаны на dsi

        // ищем запрашиваемый элемент
        somi::dsi::tag_item* item = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!item)
            // отсутствует
            return nullptr;

        // обычный тэг или последовательность ?
        if (node.getEVR() == EVR_SQ)
        {
            // указан индекс набора данных в последовательности ?
            if (node.getItemNo() < 0)
                // нет, возвращаем целиком
                return std::make_unique<element>(m_index, item);

            somi::dsi::node* item_ = somi::dsi::itemToNode(item);
            if (!item_)
                return nullptr;

            // возвращаем набор данных последовательности по индексу
            unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
            somi::dsi::tag_item* subitem = item_->get_tag(itemNo);
            const somi::dsi::node* subnode = somi::dsi::itemToNode(subitem);
            if (!subnode)
                return nullptr;
            return std::make_unique<somi::data::element>(item_, subitem);
        }
        // обычный элемент
        return std::make_unique<somi::data::element>(m_index, item);
    }
#endif

    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return nullptr;

    // данные основаны на прямом доступе к DICOM полям
    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return nullptr;

    DcmElement* element = nullptr;
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        return nullptr;

    // в текущий момент element может работать только с конечными узлами
    if (element->ident() != EVR_SQ)
        return std::make_unique<somi::data::element>(element);

    return nullptr;
}

std::unique_ptr<element> object::getElement(const somi::dicom::Path& path) const
{
    if (path.nodes().empty())
        return {};

    if (path.nodes().size() == 1)
        return getElement(path.nodes().front());

    std::unique_ptr<element> r;
    somi::dicom::Path path_(path);

    iterate_ro(path_,
        0,
        [&r](const somi::dicom::Path& dpath, const somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.getElement(dpath.nodes().back());
            }
            return false;
        });
    return r;
}

// caller is responsible for freeing
std::unique_ptr<element> object::getElement(std::string_view path) const
{
    somi::dicom::Path int_path;

    if (int_path.parse(path, false).bad())
        return nullptr;

    return getElement(int_path);
}

object::match_result object::getElement(
    const somi::dicom::Path& path, get_result_type& out_result, bool asString, DcmEVR* evr) const
{
    if (path.nodes().empty())
        return morNotFound;

    if (path.nodes().size() == 1)
        return getElement(path.nodes().front(), out_result, asString, evr);

    object::match_result r = morNotFound;
    somi::dicom::Path path_(path);

    iterate_ro(path_,
        0,
        [&r, &out_result, &asString, &evr](const somi::dicom::Path& dpath, const somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.getElement(dpath.nodes().back(), out_result, asString, evr);
            }
            return false;
        });
    return r;
}

object::match_result object::getElement(std::string_view path, get_result_type& out_result, bool asString, DcmEVR* evr) const
{
    somi::dicom::Path int_path;

    if (int_path.parse(path, false).bad())
        return morNotFound;

    return getElement(int_path, out_result, asString, evr);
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

object::match_result object::getElement(const DcmTag& tag, get_result_type& out_result, bool asString, DcmEVR* evr) const
{
    return getElement(somi::dicom::PathNode(tag), out_result, asString, evr);
}

object::match_result object::getElement(
    const somi::dicom::PathNode& node, get_result_type& out_result, bool asString, DcmEVR* evr) const
{
    OFCondition cond;

    if (!node.isSingleTag())
        return morNotFound;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // данные основаны на dsi

        // ищем искомый элемент
        const somi::dsi::tag_item* item
            = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
        if (!item)
            // нет элемента
            return morNotFound;

        // обычный тэг или последовательность ?
        if (isArray(item))
        {
            // для последовательности мы не можем сформировать значение ответа
            return morNotFound;
        }

        if (evr)
        {
            // клиент хочет знать VR элемента
            *evr = m_index->get_tag_evr(item);
            // если в конфигурации dsi нет информации
            if (*evr == EVR_UNKNOWN)
            {
                // берём из таблиц dcmtk
                DcmTag tag;
                cond = node.makeTag(tag);
                if (cond.good())
                {
                    *evr = tag.getEVR();
                }
            }
        }

        if (item->len == 0)
            return morEmpty;

        if (asString || DSI_DATA_TYPE(item) == somi::dsi::data_type_t::STRING)
        {
            std::string strRes;
            if (!m_index->getString(item, strRes, static_cast<int>(node.getItemNo())))
                return morNotFound;

            out_result.emplace<std::string>(std::move(strRes));
            return morFound;
        }

        if (DSI_DATA_TYPE(item) == somi::dsi::data_type_t::INTEGER)
        {
            // считаем itemNo < 0 за индекс 0
            unsigned int itemNo = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            if (itemNo >= m_index->get_vm(item))
                return morNotFound;
            int64_t intRes = m_index->get_value<int>(item, itemNo);
            out_result.emplace<int64_t>(intRes);
            return morFound;
        }
        else if (DSI_DATA_TYPE(item) == somi::dsi::data_type_t::INT64)
        {
            // считаем itemNo < 0 за индекс 0
            unsigned int itemNo = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            if (itemNo >= m_index->get_vm(item))
                return morNotFound;
            int64_t intRes = m_index->get_value<int64_t>(item, itemNo);
            out_result.emplace<int64_t>(intRes);
            return morFound;
        }
        else if (DSI_DATA_TYPE(item) == somi::dsi::data_type_t::UINT64)
        {
            // считаем itemNo < 0 за индекс 0
            unsigned int itemNo = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            if (itemNo >= m_index->get_vm(item))
                return morNotFound;
            uint64_t intRes = m_index->get_value<uint64_t>(item, itemNo);
            out_result.emplace<uint64_t>(intRes);
            return morFound;
        }
        else if (DSI_DATA_TYPE(item) == somi::dsi::data_type_t::DOUBLE)
        {
            // считаем itemNo < 0 за индекс 0
            unsigned int itemNo = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            if (itemNo >= m_index->get_vm(item))
                return morNotFound;
            double dblRes = m_index->get_value<double>(item, itemNo);
            out_result.emplace<double>(dblRes);
            return morFound;
        }
        return morNotFound;
    }
#endif

    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return morNotFound;

    DcmTag tag;
    cond = node.makeTag(tag);
    if (cond.bad())
        return morNotFound;

    if (evr)
    {
        *evr = tag.getEVR();
    }

    DcmElement* element = nullptr;
    if (dataSet->findAndGetElement(tag, element).bad() || element == nullptr)
        return morNotFound;

    if (element->ident() == EVR_SQ)
        // для последовательности мы не можем сформировать значение ответа
        return morNotFound;

    if (element->getLength() == 0)
        return morEmpty;

    if (asString)
    {
        std::string strRes;
        if (node.getItemNo() >= 0)
        {
            cond = element->getOFString(strRes, static_cast<unsigned long>(node.getItemNo()));
        }
        else
        {
            cond = element->getOFStringArray(strRes);
        }
        if (cond.bad())
            return morNotFound;
        out_result.emplace<std::string>(std::move(strRes));
        return morFound;
    }

    switch (element->ident())
    {
        case EVR_UL:
        case EVR_up:
        {
            Uint32 ul;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getUint32(ul, itemNo).bad())
                return morNotFound;
            out_result.emplace<uint64_t>(ul);
            return morFound;
        }
        case EVR_SL:
        {
            Sint32 sl;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getSint32(sl, itemNo).bad())
                return morNotFound;
            out_result.emplace<int64_t>(sl);
            return morFound;
        }
        case EVR_US:
        case EVR_xs:
        case EVR_lt:
        {
            Uint16 us;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getUint16(us, itemNo).bad())
                return morNotFound;
            out_result.emplace<uint64_t>(us);
            return morFound;
        }
        case EVR_SS:
        {
            Sint16 ss;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getSint16(ss, itemNo).bad())
                return morNotFound;
            out_result.emplace<int64_t>(ss);
            return morFound;
        }
        case EVR_FL:
        {
            Float32 fl;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getFloat32(fl, itemNo).bad())
                return morNotFound;
            out_result.emplace<double>(fl);
            return morFound;
        }
        case EVR_FD:
        {
            Float64 fld;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getFloat64(fld, itemNo).bad())
                return morNotFound;
            out_result.emplace<double>(fld);
            return morFound;
        }
        case EVR_SV:
        {
            int64_t sv;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getSint64(sv, itemNo).bad())
                return morNotFound;
            out_result.emplace<int64_t>(sv);
            return morFound;
        }
        case EVR_UV:
        {
            uint64_t uv;
            // считаем itemNo < 0 за индекс 0
            unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
            if (element->getUint64(uv, itemNo).bad())
                return morNotFound;
            out_result.emplace<uint64_t>(uv);
            return morFound;
        }
        default:
        {
            std::string strRes;
            if (node.getItemNo() >= 0)
            {
                cond = element->getOFString(strRes, static_cast<unsigned long>(node.getItemNo()));
            }
            else
            {
                cond = element->getOFStringArray(strRes);
            }
            if (cond.bad())
                return morNotFound;
            out_result.emplace<std::string>(std::move(strRes));
            return morFound;
        }
    }
    return morNotFound;
}

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
object::match_result object::getDsiNamedElement(const std::string& path, get_result_type& out_result, bool asString) const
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
                std::string strRes;
                if (!dsi->getString(node, strRes))
                    return morNotFound;
                out_result.emplace<std::string>(std::move(strRes));
                return morFound;
            }
            if (DSI_DATA_TYPE(node) == somi::dsi::data_type_t::STRING)
            {
                out_result.emplace<std::string>(dsi->get_string(node));
                return morFound;
            }
            else if (DSI_DATA_TYPE(node) == somi::dsi::data_type_t::INTEGER)
            {
                int64_t intRes = dsi->get_value<int>(node);
                out_result.emplace<int64_t>(intRes);
                return morFound;
            }
            else if (DSI_DATA_TYPE(node) == somi::dsi::data_type_t::DOUBLE)
            {
                double dblRes = dsi->get_value<double>(node);
                out_result.emplace<double>(dblRes);
                return morFound;
            }
            else if (DSI_DATA_TYPE(node) == somi::dsi::data_type_t::INT64)
            {
                int64_t intRes = dsi->get_value<int64_t>(node);
                out_result.emplace<int64_t>(intRes);
                return morFound;
            }
            else if (DSI_DATA_TYPE(node) == somi::dsi::data_type_t::UINT64)
            {
                uint64_t intRes = dsi->get_value<uint64_t>(node);
                out_result.emplace<uint64_t>(intRes);
                return morFound;
            }
        }
    }

    return morNotFound;
}
#endif

OFCondition object::setElement(
    const somi::dicom::Path& path, const std::string& strRes, const bool* checkPrivateReservations)
{
    if (path.nodes().empty())
        return EC_IllegalParameter;

    if (path.nodes().size() == 1)
        return setElement(path.nodes().front(), strRes, checkPrivateReservations);

    OFCondition r = EC_IllegalCall;
    somi::dicom::Path path_(path);

    iterate_rw(path_,
        0,
        [&r, &strRes, checkPrivateReservations](const somi::dicom::Path& dpath, somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.setElement(dpath.nodes().back(), strRes, checkPrivateReservations);
            }
            return false;
        });
    return r;
}

OFCondition object::setElement(
    std::string_view path, const std::string& value, DcmEVR evr, const bool* checkPrivateReservations)
{
    somi::dicom::Path int_path;

    OFCondition cond = int_path.parse(path, false);
    if (cond.bad())
        return cond;

    if (path.empty())
        return EC_IllegalParameter;

    if (evr != EVR_UNKNOWN)
        // если был передан VR устанавливаем его вместо библиотечного
        int_path.nodes().back().setEVR(evr);

    return setElement(int_path, value, checkPrivateReservations);
}

OFCondition object::setElement(const DcmTag& tag, const std::string& value, const bool* checkPrivateReservations)
{
    return setElement(somi::dicom::PathNode(tag), value, checkPrivateReservations);
}

OFCondition object::setElement(
    const somi::dicom::PathNode& node, const std::string& value, const bool* checkPrivateReservations)
{
    if (!node.isSingleTag())
        return EC_IllegalParameter;

    // создаём описание DICOM тэга
    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return cond;

    bool checkPrivateReservations_ = checkPrivateReservations ? *checkPrivateReservations : m_checkPrivateReservations;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // работаем с данными основанными на dsi

        if (node.getEVR() == EVR_SQ)
        {
            if (!value.empty())
                // мы не можем присвоить значение элементу типа SQ
                return EC_IllegalParameter;

            // для SQ мы обеспечиваем её существование и достаточное количество items внутри
            // если узел в дереве данных имеет неверный тип - пересоздаём его как SQ
            somi::dsi::node* index
                = m_index->findSubTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
            if (!index)
            {
                // последовательности ещё нет, создаём или переписываем
                index = m_index->setMap((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
                if (!index)
                    return EC_MemoryExhausted;
            }
            else if (node.getItemNo() < 0)
            {
                // если itemNo не указан и переданное значение - пустое
                // мы удаляем все содержимое последовательности
                index->clear();
            }

            if (!index->isArray())
                // последовательность должна быть типа Array
                return EC_IllegalCall;

            // секвенция в dsi устроена как массив узлов с индексами 0..(size-1)
            // если номер элемента не задан используем 0
            unsigned int itemNo_ = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            // если элемента нет
            if (itemNo_ >= index->get_num_tags())
            {
                // дополняем SQ новым(и) Item
                while (itemNo_ >= index->get_num_tags())
                {
                    if (!index->insertMap(index->get_num_tags()))
                        return EC_MemoryExhausted;
                }
            }
            // последовательность создана успешно
            return EC_Normal;
        }

        // работаем с обычным элементом данных

        // клиент хочет установить одну из ячеек массива данных 0..VM-1 элемента ?
        if (node.getItemNo() >= 0)
        {
            // проверяем наличие элемента
            somi::dsi::tag_item* item
                = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
            if (item)
            {
                DcmEVR item_evr = m_index->get_tag_evr(item);
                if (item_evr != EVR_UNKNOWN && item_evr == node.getEVR())
                {
                    // элемент существует и имеет тот же тип
                    // устанавливаем ячейку элемента
                    if (!m_index->set_value(item, static_cast<unsigned int>(node.getItemNo()), value))
                        return EC_IllegalCall;
                    return EC_Normal;
                }
            }
            // элемента нет или его тип не совпадает с указанным в атрибутах пути
            return EC_IllegalCall;
        }

        // создаём с нуля или полностью заменяем
        // создаём DICOM элемент на базе которого будет обновлен DSI
        DcmElement* element = nullptr;
        cond = DcmItem::newDicomElementWithVR(element, tag);
        if (cond.bad())
            return cond;
        if (!element)
            return EC_MemoryExhausted;

        if (!value.empty())
        {
            cond = element->putOFStringArray(value);
            if (cond.bad())
            {
                delete element;
                return cond;
            }
        }
        cond = m_index->addDcmElement(*element);
        delete element;
        if (cond.bad())
            return cond;
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return EC_IllegalCall;

    // получаем искомый элемент
    DcmElement* element = nullptr;
    cond = dataSet->findAndGetElement(tag, element);
    if (cond.bad() || !element)
    {
        // нет его, создаём согласно спецификации тэга
        cond = DcmItem::newDicomElementWithVR(element, tag);
        if (cond.bad())
            return cond;
        // добавляем в датасет
        cond = dataSet->insert(element, OFTrue);
        if (cond.bad())
        {
            delete element;
            return cond;
        }
    }

    if (checkPrivateReservations_ && tag.isPrivate() && !tag.getPrivateCreator().empty())
    {
        // проверяем наличие полей резервирования областей приватных тэгов
        // DICOM PS3.5, 7.8.1 Private Data Element Tags
        cond = checkPrivateTagReservation(dataSet, tag);
        if (cond.bad())
        {
            // исправляем их отсутствие
            cond = addPrivateTagReservation(dataSet, tag);
            if (cond.bad())
                return cond;
        }
    }

    if (element->ident() == EVR_SQ)
    {
        if (!value.empty())
            // мы не можем присвоить значение элементу типа SQ
            return EC_IllegalParameter;

        // установка последовательности
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);
        if (node.getItemNo() < 0)
        {
            // если itemNo не указан и переданное значение - пустое
            // мы удаляем все содержимое последовательности
            seq->clear();
        }

        // если указан номер под-элемента последовательности - создаём его
        // если не указан но создаем хотя бы один пустой item
        unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
        DcmItem* sub_item = seq->getItem(itemNo);
        if (!sub_item)
        {
            // дополняем список items слева до требуемого размера
            while (itemNo >= seq->card())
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
        }
        return EC_Normal;
    }

    if (node.getItemNo() < 0 && value.empty())
    {
        // очищаем значение элемента
        element->clear();
        return EC_Normal;
    }

    // обычный элемент, установка целиком или одной из ячеек значения
    switch (element->ident())
    {
        case EVR_OB:
        case EVR_UN:
        case EVR_ox:
        case EVR_PixelData:
        case EVR_OverlayData:
            // 8 битные данные
            if (node.getItemNo() >= 0)
            {
                // позиция размещения новых данных
                unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                // размер массива данных элемента
                unsigned long data_size = element->getNumberOfValues();
                if (itemNo >= data_size)
                    return EC_IllegalParameter;
                Uint8* fValue;
                // запрашиваем текущие данные
                cond = element->getUint8Array(fValue);
                if (cond.bad())
                    return cond;
                // вычисляем размер копируемых данных, обрезаем по правому краю если не влезают в исходный массив
                size_t elements_to_copy = std::min(data_size - itemNo, value.size());
                if (elements_to_copy > 0)
                    memcpy(fValue + itemNo, value.data(), elements_to_copy);
            }
            else
            {
                cond = element->putUint8Array(reinterpret_cast<const Uint8*>(value.c_str()), value.length());
            }
            break;
        case EVR_lt:
        case EVR_OW:
            // 16 битные данные
            if (node.getItemNo() >= 0)
            {
                // позиция размещения новых данных
                unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                // размер массива данных элемента
                unsigned long data_size = element->getNumberOfValues();
                if (itemNo >= data_size)
                    return EC_IllegalParameter;
                Uint16* fValue;
                // запрашиваем текущие данные
                cond = element->getUint16Array(fValue);
                if (cond.bad())
                    return cond;
                // вычисляем размер копируемых данных, обрезаем по правому краю если не влезают в исходный массив
                size_t elements_to_copy = std::min(2 * (data_size - itemNo), value.size());
                if (elements_to_copy > 0)
                    memcpy(fValue + itemNo, value.data(), elements_to_copy);
            }
            else
            {
                cond = element->putUint16Array(reinterpret_cast<const Uint16*>(value.c_str()), value.length() >> 1);
            }
            break;
        default:
        {
            if (node.getItemNo() >= 0)
            {
                try
                {
                    // универсальная но медленная реализация через строки
                    unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                    unsigned long vm = element->getVM();
                    std::vector<std::string> v;
                    v.reserve(vm + 1);
                    for (unsigned long i = 0; i < vm; ++i)
                    {
                        std::string strRes;
                        cond = element->getOFString(strRes, i);
                        if (cond.bad())
                            return cond;
                        v.emplace_back(std::move(strRes));
                    }
                    while (v.size() <= itemNo)
                    {
                        v.emplace_back(std::string{});
                    }
                    v[itemNo] = value;
                    cond = element->putOFStringArray(somi::strutil::join("\\", v));
                }
                catch (...)
                {
                    return EC_MemoryExhausted;
                }
            }
            else
            {
                cond = element->putOFStringArray(value);
            }
        }
        break;
    }
    if (cond.bad())
        return cond;

    return EC_Normal;
}

OFCondition object::insertElement(
    const somi::dicom::Path& path, const std::string& strRes, const bool* checkPrivateReservations)
{
    if (path.nodes().empty())
        return EC_IllegalParameter;

    if (path.nodes().size() == 1)
        return insertElement(path.nodes().front(), strRes, checkPrivateReservations);

    OFCondition r = EC_IllegalCall;
    somi::dicom::Path path_(path);

    iterate_rw(path_,
        0,
        [&r, &strRes, checkPrivateReservations](const somi::dicom::Path& dpath, somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.insertElement(dpath.nodes().back(), strRes, checkPrivateReservations);
            }
            return false;
        });
    return r;
}

OFCondition object::insertElement(
    std::string_view path, const std::string& value, DcmEVR evr, const bool* checkPrivateReservations)
{
    somi::dicom::Path int_path;

    OFCondition cond = int_path.parse(path, false);
    if (cond.bad())
        return cond;

    if (evr != EVR_UNKNOWN)
        // если был передан VR устанавливаем его вместо библиотечного
        int_path.nodes().back().setEVR(evr);

    return insertElement(int_path, value, checkPrivateReservations);
}

OFCondition object::insertElement(
    const somi::dicom::PathNode& node, const std::string& value, const bool* checkPrivateReservations)
{
    if (!node.isSingleTag())
        return EC_IllegalParameter;

    // создаём описание DICOM тэга
    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return cond;

    bool checkPrivateReservations_ = checkPrivateReservations ? *checkPrivateReservations : m_checkPrivateReservations;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        // работаем с данными основанными на dsi

        if (node.getEVR() == EVR_SQ)
        {
            if (!value.empty())
                // мы не можем присвоить значение элементу типа SQ
                return EC_IllegalParameter;

            // для SQ мы обеспечиваем её существование и достаточное количество items внутри
            // если узел в дереве данных имеет неверный тип - пересоздаём его как SQ
            somi::dsi::node* index
                = m_index->findSubTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
            if (!index)
            {
                // последовательности ещё нет, создаём или переписываем
                index = m_index->setArray((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
                if (!index)
                    return EC_MemoryExhausted;
            }
            else if (node.getItemNo() < 0)
            {
                // если itemNo не указан и переданное значение - пустое
                // мы удаляем все содержимое последовательности
                index->clear();
            }

            if (!index->isArray())
                // последовательность должна быть типа Array
                return EC_IllegalCall;

            // секвенция в dsi устроена как массив узлов с индексами 0..(size-1)
            // если номер элемента не задан используем 0
            unsigned int itemNo_ = static_cast<unsigned int>(std::max(0l, node.getItemNo()));
            // если элемента нет
            if (itemNo_ >= index->get_num_tags())
            {
                // дополняем SQ новым(и) Item
                while (itemNo_ >= index->get_num_tags())
                {
                    if (!index->insertMap(index->get_num_tags()))
                        return EC_MemoryExhausted;
                }
            }
            else
            {
                // добавляем новый Item в позицию
                if (!index->insertMap(itemNo_))
                    return EC_MemoryExhausted;
            }
            // последовательность создана успешно
            return EC_Normal;
        }

        // работаем с обычным элементом данных

        // клиент хочет установить одну из ячеек массива данных 0..VM-1 элемента ?
        if (node.getItemNo() >= 0)
        {
            // проверяем наличие элемента
            somi::dsi::tag_item* item
                = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());
            if (item)
            {
                DcmEVR item_evr = m_index->get_tag_evr(item);
                if (item_evr != EVR_UNKNOWN && item_evr == node.getEVR())
                {
                    // элемент существует и имеет тот же тип
                    // устанавливаем ячейку элемента
                    if (!m_index->insert_value(item, static_cast<unsigned int>(node.getItemNo()), value))
                        return EC_IllegalCall;
                    return EC_Normal;
                }
            }
            // элемента нет или его тип не совпадает с указанным в атрибутах пути
            return EC_IllegalCall;
        }

        // создаём с нуля или полностью заменяем
        // создаём DICOM элемент на базе которого будет обновлен DSI
        DcmElement* element = nullptr;
        cond = DcmItem::newDicomElementWithVR(element, tag);
        if (cond.bad())
            return cond;
        if (!element)
            return EC_MemoryExhausted;

        if (!value.empty())
        {
            cond = element->putOFStringArray(value);
            if (cond.bad())
            {
                delete element;
                return cond;
            }
        }
        cond = m_index->addDcmElement(*element);
        delete element;
        if (cond.bad())
            return cond;
        return EC_Normal;
    }
#endif

    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return EC_IllegalCall;

    // получаем искомый элемент
    DcmElement* element = nullptr;
    cond = dataSet->findAndGetElement(tag, element);
    if (cond.bad() || !element)
    {
        // нет его, создаём согласно спецификации тэга
        cond = DcmItem::newDicomElementWithVR(element, tag);
        if (cond.bad())
            return cond;
        // добавляем в датасет
        cond = dataSet->insert(element, OFTrue);
        if (cond.bad())
        {
            delete element;
            return cond;
        }
    }

    if (checkPrivateReservations_ && tag.isPrivate() && !tag.getPrivateCreator().empty())
    {
        // проверяем наличие полей резервирования областей приватных тэгов
        // DICOM PS3.5, 7.8.1 Private Data Element Tags
        cond = checkPrivateTagReservation(dataSet, tag);
        if (cond.bad())
        {
            // исправляем их отсутствие
            cond = addPrivateTagReservation(dataSet, tag);
            if (cond.bad())
                return cond;
        }
    }

    if (element->ident() == EVR_SQ)
    {
        if (!value.empty())
            // мы не можем присвоить значение элементу типа SQ
            return EC_IllegalParameter;

        // установка последовательности
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);
        if (node.getItemNo() < 0)
        {
            // если itemNo не указан и переданное значение - пустое
            // мы удаляем все содержимое последовательности
            seq->clear();
        }

        // если указан номер под-элемента последовательности - создаём его
        // если не указан но создаем хотя бы один пустой item
        unsigned long itemNo = static_cast<unsigned long>(std::max(0l, node.getItemNo()));
        if (itemNo >= seq->card())
        {
            // дополняем список items слева до требуемого размера
            while (itemNo >= seq->card())
            {
                DcmItem* sub_item = new DcmItem();
                if (!sub_item)
                    return EC_MemoryExhausted;

                cond = seq->append(sub_item);
                if (cond.bad())
                {
                    delete sub_item;
                    return cond;
                }
            }
        }
        else
        {
            // вставка Item в указанную itemNo позицию

            DcmItem* sub_item = new DcmItem();
            if (!sub_item)
                return EC_MemoryExhausted;

            cond = seq->insert(sub_item, itemNo, OFTrue);
            if (cond.bad())
            {
                delete sub_item;
                return cond;
            }
        }

        return EC_Normal;
    }

    if (node.getItemNo() < 0 && value.empty())
    {
        // очищаем значение элемента
        element->clear();
        return EC_Normal;
    }

    // обычный элемент, установка целиком или одной из ячеек значения
    switch (element->ident())
    {
        case EVR_OB:
        case EVR_UN:
        case EVR_ox:
        case EVR_PixelData:
        case EVR_OverlayData:
            // 8 битные данные
            if (node.getItemNo() >= 0)
            {
                // позиция размещения новых данных
                unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                // размер массива данных элемента
                unsigned long data_size = element->getNumberOfValues();
                if (itemNo >= data_size)
                    return EC_IllegalParameter;
                Uint8* fValue;
                // запрашиваем текущие данные
                cond = element->getUint8Array(fValue);
                if (cond.bad())
                    return cond;
                // вычисляем размер копируемых данных, обрезаем по правому краю если не влезают в исходный массив
                size_t elements_to_copy = std::min(data_size - itemNo, value.size());
                if (elements_to_copy > 0)
                    memcpy(fValue + itemNo, value.data(), elements_to_copy);
            }
            else
            {
                cond = element->putUint8Array(reinterpret_cast<const Uint8*>(value.c_str()), value.length());
            }
            break;
        case EVR_lt:
        case EVR_OW:
            // 16 битные данные
            if (node.getItemNo() >= 0)
            {
                // позиция размещения новых данных
                unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                // размер массива данных элемента
                unsigned long data_size = element->getNumberOfValues();
                if (itemNo >= data_size)
                    return EC_IllegalParameter;
                Uint16* fValue;
                // запрашиваем текущие данные
                cond = element->getUint16Array(fValue);
                if (cond.bad())
                    return cond;
                // вычисляем размер копируемых данных, обрезаем по правому краю если не влезают в исходный массив
                size_t elements_to_copy = std::min(2 * (data_size - itemNo), value.size());
                if (elements_to_copy > 0)
                    memcpy(fValue + itemNo, value.data(), elements_to_copy);
            }
            else
            {
                cond = element->putUint16Array(reinterpret_cast<const Uint16*>(value.c_str()), value.length() >> 1);
            }
            break;
        default:
        {
            if (node.getItemNo() >= 0)
            {
                try
                {
                    // универсальная но медленная реализация через строки
                    unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
                    unsigned long vm = element->getVM();
                    std::vector<std::string> v;
                    v.reserve(vm + 1);
                    for (unsigned long i = 0; i < vm; ++i)
                    {
                        std::string strRes;
                        cond = element->getOFString(strRes, i);
                        if (cond.bad())
                            return cond;
                        v.emplace_back(std::move(strRes));
                    }
                    while (v.size() < itemNo)
                    {
                        v.emplace_back(std::string{});
                    }
                    v.insert(v.begin() + node.getItemNo(), value);
                    cond = element->putOFStringArray(somi::strutil::join("\\", v));
                }
                catch (...)
                {
                    return EC_MemoryExhausted;
                }
            }
            else
            {
                cond = element->putOFStringArray(value);
            }
        }
        break;
    }
    if (cond.bad())
        return cond;

    return EC_Normal;
}

OFCondition object::setPixelData(
    const somi::dicom::Path& path, void* pixData, Uint32 length, E_TransferSyntax trsyn)
{
    if (path.nodes().empty())
        return EC_IllegalParameter;

    if (path.nodes().size() == 1)
        return setPixelData(path.nodes().front(), pixData, length, trsyn);

    OFCondition r = EC_IllegalCall;
    somi::dicom::Path path_(path);

    iterate_rw(path_,
        0,
        [&r, pixData, length, trsyn](const somi::dicom::Path& dpath, somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.setPixelData(dpath.nodes().back(), pixData, length, trsyn);
            }
            return false;
        });
    return r;
}

OFCondition object::setPixelData(
    const somi::dicom::PathNode& node, void* pixData, Uint32 length, E_TransferSyntax trsyn)
{
    if (!node.isSingleTag())
        return EC_IllegalParameter;

    DcmItem* dataSet = m_dset ? m_dset : m_item;
    if (!dataSet)
        return EC_IllegalParameter;

    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return cond;

    DcmElement* element = nullptr;
    DcmXfer xfer(trsyn);

    if (tag == DCM_PixelData)
    {
        if (xfer.isPixelDataCompressed())
        {
            DcmPixelSequence* pixelSequence = nullptr;
            DcmPixelItem* offsetTable = nullptr;

            pixelSequence = new DcmPixelSequence(DCM_PixelSequenceTag);
            offsetTable = new DcmPixelItem(DCM_PixelItemTag);

            cond = pixelSequence->insert(offsetTable);

            if (cond.bad())
            {
                delete offsetTable;
                offsetTable = nullptr;
                delete pixelSequence;
                pixelSequence = nullptr;
                return cond;
            }

            DcmOffsetList dummyList;
            cond = pixelSequence->storeCompressedFrame(dummyList, OFreinterpret_cast(Uint8*, pixData), length, 0);

            if (cond.bad())
            {
                delete pixelSequence;
                pixelSequence = nullptr;
                return cond;
            }

            DcmPixelData* pixelData = new DcmPixelData(DCM_PixelData);
            if (pixelData == nullptr)
            {
                delete pixelSequence;
                pixelSequence = nullptr;
                return EC_MemoryExhausted;
            }
            /* tell pixel data element that this is the original presentation of the pixel data
             * pixel data and how it compressed
             */
            pixelData->putOriginalRepresentation(trsyn, nullptr, pixelSequence);
            cond = dataSet->insert(pixelData);
            if (cond.bad())
            {
                delete pixelData;
                pixelData = nullptr;  // also deletes contained pixel sequence
                return cond;
            }
        }
        else
        {
            DcmPixelData* pixelData = new DcmPixelData(DCM_PixelData);

            // not sure about this, check it later, taken from dump2dcm.cc
            //                    pixelData->setNonEncapsulationFlag(true);

            element = pixelData;
            if (node.getEVR() == EVR_OB || node.getEVR() == EVR_OW)
                element->setVR(node.getEVR());

            if (element->getVR() == EVR_OB)
            {
                element->putUint8Array(OFstatic_cast(Uint8*, pixData), length);
            }
            else if (element->getVR() == EVR_OW)
            {
                element->putUint16Array(OFstatic_cast(Uint16*, pixData), length >> 1);
            }

            cond = dataSet->insert(element, true);
            if (cond.bad())
            {
                delete element;
                return cond;
            }
        }
    }
    else
        return EC_IllegalParameter;

    if (m_dset)
    {
        m_dset->updateOriginalXfer();
    }

    return EC_Normal;
}

OFCondition object::setPixelData(std::string_view path, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr)
{
    somi::dicom::Path pathInt;

    OFCondition cond = pathInt.parse(path, false);
    if (cond.bad())
        return cond;

    if (evr != EVR_UNKNOWN)
        // если был передан VR устанавливаем его вместо библиотечного
        pathInt.nodes().back().setEVR(evr);

    return setPixelData(pathInt, pixData, length, trsyn);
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


OFCondition object::removeElement(const somi::dicom::Path& path, DcmObject** removedElement)
{
    if (path.nodes().empty())
        return EC_IllegalParameter;

    if (path.nodes().size() == 1)
        return removeElement(path.nodes().front(), removedElement);

    OFCondition r = EC_IllegalCall;
    somi::dicom::Path path_(path);

    iterate_rw(path_,
        0,
        [&r, &removedElement](const somi::dicom::Path& dpath, somi::data::object& dataset)
        {
            if (!dpath.nodes().empty())
            {
                r = dataset.removeElement(dpath.nodes().back(), removedElement);
            }
            return false;
        });
    return r;
}

OFCondition object::removeElement(const somi::dicom::PathNode& node, DcmObject** removedElement)
{
    if (removedElement)
        *removedElement = nullptr;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    if (m_index)
    {
        if (!node.isSingleTag())
        {
            // массовое удаление
            std::list<unsigned int> rlist;
            for (unsigned int i = 0; i < m_index->get_num_tags(); ++i)
            {
                const somi::dsi::tag_item* item = m_index->get_tag(i);
                if (!item)
                    continue;
                uint16_t grp = static_cast<uint16_t>((item->name >> 16) & 0xffff);
                uint16_t elm = item->name & 0xffff;
                if (node.matches(grp, elm))
                {
                    rlist.push_back(i);
                }
            }
            m_index->remove_tag(rlist);

            return EC_Normal;
        }

        // пытаемся прочитать данные элемента если он существует
        somi::dsi::tag_item* item = m_index->findTag((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement());

        // удаление связано с последовательностью ?
        if (somi::dsi::isArray(item))
        {
            // да, это похоже на SQ
            if (node.getItemNo() >= 0)
            {
                // заказано удаление конкретного item в последовательности
                unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());

                somi::dsi::node* seq = somi::dsi::itemToNode(item);
                if (!seq)
                    // в дереве данных не последовательность, нарушение логической структуры
                    return EC_IllegalCall;
                // удаляем элемент SQ
                // TODO: нужно проверить количество на 0 и вернуть обратно одну пустую?
                if (!seq->remove_tag(itemNo))
                    return EC_TagNotFound;
                return EC_Normal;
            }
        }

        // работа с обычным типом элементов (не SQ)

        // проверяем указан ли itemNo
        if (node.getItemNo() >= 0)
        {
            // элемента нет, удалять нечего
            if (!item)
                return EC_TagNotFound;
            // заказано удаление конкретной ячейки в массиве значений элемента
            unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());
            if (!m_index->remove_value(item, itemNo))
                return EC_TagNotFound;
            return EC_Normal;
        }

        if (!item)
            return EC_TagNotFound;

        // удаление элемента целиком
        if (!m_index->remove((static_cast<unsigned int>(node.getGroup()) << 16) | node.getElement()))
            return EC_TagNotFound;
        return EC_Normal;
    }
#endif
    DcmItem* dataSet = getDataset(node);
    if (!dataSet)
        return EC_IllegalCall;

    if (!node.isSingleTag())
    {
        // массовое удаление, медленное, нужно переделать
        unsigned long card = dataSet->card();
        for (unsigned long i = 0; i < card;)
        {
            DcmElement* element = dataSet->getElement(i);
            if (!element)
            {
                ++i;
                continue;
            }
            if (node.matches(element->getGTag(), element->getETag()))
            {
                DcmElement* elm = dataSet->remove(i);
                if (!elm)
                    return EC_MemoryExhausted;
                delete elm;
                card = dataSet->card();
            }
            else
                ++i;
        }
        return EC_Normal;
    }

    DcmTag tag;
    OFCondition cond = node.makeTag(tag);
    if (cond.bad())
        return cond;

    DcmElement* element;
    cond = dataSet->findAndGetElement(tag, element);
    if (cond.bad())
        return cond;

    // удаление связано с последовательностью ?
    if (element->ident() == EVR_SQ)
    {
        DcmSequenceOfItems* seq = OFstatic_cast(DcmSequenceOfItems*, element);

        // для секвенций позволяем удаление Item по номеру
        if (node.getItemNo() >= 0)
        {
            // заказано удаление конкретного item в последовательности
            unsigned int itemNo = static_cast<unsigned int>(node.getItemNo());

            DcmItem* item = seq->remove(itemNo);
            if (!item)
                return EC_TagNotFound;
            // TODO: нужно проверить количество на 0 и вернуть обратно одну пустую?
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

    if (node.getItemNo() >= 0)
    {
        // заказано удаление ячейки значения элемента
        unsigned long itemNo = static_cast<unsigned long>(node.getItemNo());
        switch (element->ident())
        {
            case EVR_OB:
            case EVR_UN:
            case EVR_ox:
            case EVR_PixelData:
            case EVR_OverlayData:
                // 8 битные данные
                {
                    unsigned long data_size = element->getNumberOfValues();
                    if (itemNo >= data_size)
                        return EC_IllegalParameter;
                    Uint8* fValue;
                    // запрашиваем текущие данные
                    cond = element->getUint8Array(fValue);
                    if (cond.bad())
                        return cond;
                    // открепляем массив данных от элемента
                    cond = element->detachValueField();
                    if (cond.bad())
                        return cond;
                    size_t elements_to_move = data_size - itemNo - 1;
                    if (elements_to_move > 0)
                    {
                        std::memmove(fValue + itemNo, fValue + itemNo + 1, elements_to_move * sizeof(Uint8));
                    }
                    data_size--;
                    cond = element->putUint8Array(fValue, data_size);
                    operator delete[](fValue, std::nothrow);
                }
                break;
            case EVR_lt:
            case EVR_OW:
                // 16 битные данные
                // cond = element->putUint16Array(reinterpret_cast<const Uint16*>(value.c_str()), value.length() >> 1);
                {
                    unsigned long data_size = element->getNumberOfValues();
                    if (itemNo >= data_size)
                        return EC_IllegalParameter;
                    Uint16* fValue;
                    // запрашиваем текущие данные
                    cond = element->getUint16Array(fValue);
                    if (cond.bad())
                        return cond;
                    // открепляем массив данных от элемента
                    cond = element->detachValueField();
                    if (cond.bad())
                        return cond;
                    size_t elements_to_move = data_size - itemNo - 1;
                    if (elements_to_move > 0)
                    {
                        std::memmove(fValue + itemNo, fValue + itemNo + 1, elements_to_move * sizeof(Uint16));
                    }
                    data_size--;
                    cond = element->putUint16Array(fValue, data_size);
                    operator delete[](fValue, std::nothrow);
                }
                break;
            default:
            {
                try
                {
                    // универсальная но медленная реализация через строки
                    unsigned long vm = element->getVM();
                    if (itemNo >= vm)
                        return EC_IllegalParameter;
                    std::vector<std::string> v;
                    v.reserve(vm);
                    for (unsigned long i = 0; i < vm; ++i)
                    {
                        std::string strRes;
                        cond = element->getOFString(strRes, i);
                        if (cond.bad())
                            return cond;
                        v.emplace_back(std::move(strRes));
                    }
                    v.erase(v.begin() + node.getItemNo());
                    cond = element->putOFStringArray(somi::strutil::join("\\", v));
                }
                catch (...)
                {
                    return EC_MemoryExhausted;
                }
            }
            break;
        }
        if (cond.bad())
            return cond;
        return EC_Normal;
    }

    // полное удаление элемента
    element = dataSet->remove(element);
    if (!element)
        return EC_TagNotFound;
    if (removedElement)
    {
        // now caller is responsible for *removedElement freeing
        *removedElement = element;
    }
    else
        delete element;

    return EC_Normal;
}

OFCondition object::removeElement(std::string_view path, DcmObject** removedElement)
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

    if ((m_dff) && (m_dff->getDataset() != nullptr))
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

        return nullptr;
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
    m_elem = nullptr;
    m_obj = obj;
    m_tag_item = e;
    m_str_item = nullptr;
}

element::element(somi::dsi::node* obj, somi::dsi::str_item* e)
{
    m_elem = nullptr;
    m_obj = obj;
    m_str_item = e;
    m_tag_item = nullptr;
}
#endif

element::element(DcmElement* e)
{
    m_elem = e;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    m_obj = nullptr;
    m_str_item = nullptr;
    m_tag_item = nullptr;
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
            return isScalar(m_str_item);
        }
        else if (m_tag_item)
        {
            return isScalar(m_tag_item);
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
        return nullptr;

    if (hasContainer(m_tag_item))
    {
        return somi::dsi::itemToNode(m_tag_item);
    }

    return nullptr;
}

somi::dsi::tag_item* element::getDsiTag() const
{
    if (!m_obj || !m_tag_item)
        return nullptr;

    return m_tag_item;
}
#endif

DcmElement* element::getElement() const
{
    return m_elem;
}

}
}
