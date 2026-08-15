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
