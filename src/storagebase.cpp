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

#include <somi/storagebase.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <somi/dsi.h>
#include <memory>
#include <string>

SomiStorageItem::SomiStorageItem(const SomiStorageItem& that)
: m_read_only(true)
, m_last_access(that.m_last_access)
, m_storage_item_removed(that.m_storage_item_removed)
{
}

void SomiStorageItem::updateLastAccessTime()
{
    m_last_access = getUpTimeSeconds();
}

// storage image
SomiStorageImage::SomiStorageImage(const std::string& SOPInstanceUID, const somi::dsi::node* data)
: m_strSOPInstanceUID(SOPInstanceUID)
{
    m_data_dsi.reset(const_cast<somi::dsi::node*>(data));
    m_data_dicom.reset();
}

SomiStorageImage::SomiStorageImage(const std::string& SOPInstanceUID, const DcmFileFormat* data)
: m_strSOPInstanceUID(SOPInstanceUID)
{
    m_data_dsi.reset();
    m_data_dicom.reset(const_cast<DcmFileFormat*>(data));
}

SomiStorageImage::SomiStorageImage(const SomiStorageImage& that)
: m_strSOPInstanceUID(that.m_strSOPInstanceUID)
, m_data_dsi(std::make_unique<somi::dsi::node>())
{
    if (that.m_data_dsi)
        m_data_dsi.reset(new somi::dsi::node(*that.m_data_dsi));

    m_data_dicom = std::make_unique<DcmFileFormat>();
    if (that.m_data_dicom)
        m_data_dicom.reset(new DcmFileFormat(*that.m_data_dicom));
}

SomiStorageImage::~SomiStorageImage()
{
}

void SomiStorageImage::release()
{
    m_data_dsi.reset();
    m_data_dicom.reset();
}

// storage study
SomiStorageStudy::SomiStorageStudy(std::string uid, std::string def_charset)
: m_uid(uid)
, m_storage(nullptr)
, m_def_charset(def_charset)
{
}

SomiStorageStudy::~SomiStorageStudy()
{
}

const std::string empty_string = "";

const std::string& SomiStorageStudy::getStorageUid() const
{
    if (m_storage)
        return m_storage->getUid();

    return empty_string;
}

const std::string& SomiStorageStudy::getStorageName() const
{
    if (m_storage)
        return m_storage->getName();

    return empty_string;
}

std::string SomiStorageStudy::getDefaultCharacterSet() const
{
    return m_def_charset;
}
