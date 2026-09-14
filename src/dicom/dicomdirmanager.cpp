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

#include <somi/dicom/dicomdirmanager.h>
#include <somi/dicom/dcfilefo.h>
#include <somi/dcmstdstrm.h>
#include <somi/utils/fsutils.h>
#include <dcmtk/dcmdata/dcwcache.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/ofstd/offile.h>
#include <errno.h>
#include <string.h>
#include <somi/dicom/error.h>
#include <somi/dicom/file_container.h>
#include <somi/logfactory.h>
#include <cstdio>
#include <filesystem>
#include <unordered_set>
#include <algorithm>
#include <exception>
#include <fstream>
#include <functional>
#include <list>
#include <tuple>
#include <utility>

class _local_resource_manager : SomiLogger
{
public:
    _local_resource_manager(const SomiLogger& logger) : SomiLogger(logger)
    {
    }

    ~_local_resource_manager() override
    {
        for (auto it = m_resources.rbegin(); it != m_resources.rend(); ++it)
        {
            try
            {
                auto func = std::get<1>(*it);
                if (func)
                    func();
            }
            catch (std::exception& e)
            {
                _somiVLOG_ERR("_local_resource_manager::~_local_resource_manager exception: [%s]", e.what());
            }
        }
    }

    void addFinalizer(const std::string& name, std::function<void()> resource)
    {
        if (m_names.find(name) != m_names.end())
        {
            return;
        }
        m_names.insert(name);
        m_resources.push_back(std::tuple(name, resource));
    }

    void removeFinalizer(const std::string& name)
    {
        // we have AT MOST ONE corresponding element with this name, so find_if is a good choice
        auto it = std::find_if(m_resources.begin(),
            m_resources.end(),
            [&](const auto& t)
            {
                return std::get<0>(t) == name;
            });
        if (it != m_resources.end())
        {
            m_resources.erase(it);
            m_names.erase(name);
        }
    }

private:
    std::list<std::tuple<std::string, std::function<void()>>> m_resources;
    std::unordered_set<std::string> m_names;
};

static const std::string DATA_DIR = "DATA";
#define FILE_SET "DICOM_SYSTEMS"
#define DICOMDIR_DEFAULT_NAME "DICOMDIR"

static DicomDirInterface::E_ApplicationProfile toAppProfile(const std::string& app_profile)
{
    if (app_profile == "AP_GeneralPurpose")
        return DicomDirInterface::AP_GeneralPurpose;
    else if (app_profile == "AP_Default")
        return DicomDirInterface::AP_Default;
    else if (app_profile == "AP_GeneralPurposeDVDJPEG")
        return DicomDirInterface::AP_GeneralPurposeDVDJPEG;
    else if (app_profile == "AP_GeneralPurposeDVDJPEG2000")
        return DicomDirInterface::AP_GeneralPurposeDVDJPEG2000;
    else if (app_profile == "AP_GeneralPurposeBDJPEG")
        return DicomDirInterface::AP_GeneralPurposeBDJPEG;
    else if (app_profile == "AP_GeneralPurposeBDJPEG2000")
        return DicomDirInterface::AP_GeneralPurposeBDJPEG2000;
    else if (app_profile == "AP_GeneralPurposeBDMPEG2MPatML")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG2MPatML;
    else if (app_profile == "AP_GeneralPurposeBDMPEG2MPatHL")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG2MPatHL;
    else if (app_profile == "AP_GeneralPurposeBDMPEG4HPatLV41")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG4HPatLV41;
    else if (app_profile == "AP_GeneralPurposeBDMPEG4HPatLV41BD")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG4HPatLV41BD;
    else if (app_profile == "AP_GeneralPurposeBDMPEG4HPatLV42_2D")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG4HPatLV42_2D;
    else if (app_profile == "AP_GeneralPurposeBDMPEG4HPatLV42_3D")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG4HPatLV42_3D;
    else if (app_profile == "AP_GeneralPurposeBDMPEG4StereoHPatLV42")
        return DicomDirInterface::AP_GeneralPurposeBDMPEG4StereoHPatLV42;
    else if (app_profile == "AP_USBandFlashJPEG")
        return DicomDirInterface::AP_USBandFlashJPEG;
    else if (app_profile == "AP_USBandFlashJPEG2000")
        return DicomDirInterface::AP_USBandFlashJPEG2000;
    else if (app_profile == "AP_MPEG2MPatMLDVD")
        return DicomDirInterface::AP_MPEG2MPatMLDVD;
    else if (app_profile == "AP_BasicCardiac")
        return DicomDirInterface::AP_BasicCardiac;
    else if (app_profile == "AP_XrayAngiographic")
        return DicomDirInterface::AP_XrayAngiographic;
    else if (app_profile == "AP_XrayAngiographicDVD")
        return DicomDirInterface::AP_XrayAngiographicDVD;
    else if (app_profile == "AP_DentalRadiograph")
        return DicomDirInterface::AP_DentalRadiograph;
    else if (app_profile == "AP_CTandMR")
        return DicomDirInterface::AP_CTandMR;
    else if (app_profile == "AP_UltrasoundIDSF")
        return DicomDirInterface::AP_UltrasoundIDSF;
    else if (app_profile == "AP_UltrasoundSCSF")
        return DicomDirInterface::AP_UltrasoundSCSF;
    else if (app_profile == "AP_UltrasoundCCSF")
        return DicomDirInterface::AP_UltrasoundCCSF;
    else if (app_profile == "AP_UltrasoundIDMF")
        return DicomDirInterface::AP_UltrasoundIDMF;
    else if (app_profile == "AP_UltrasoundSCMF")
        return DicomDirInterface::AP_UltrasoundSCMF;
    else if (app_profile == "AP_UltrasoundCCMF")
        return DicomDirInterface::AP_UltrasoundCCMF;
    else if (app_profile == "AP_TwelveLeadECG")
        return DicomDirInterface::AP_TwelveLeadECG;
    else if (app_profile == "AP_HemodynamicWaveform")
        return DicomDirInterface::AP_HemodynamicWaveform;

    return DicomDirInterface::AP_Default;
}

const std::string& SomiDicomDirManager::getDicomDataInternalPath()
{
    return DATA_DIR;
}

SomiDicomDirManager::SomiDicomDirManager(
    const SomiLogger& logger, const std::string& workPath, std::shared_ptr<SomiContainer> container)
: SomiLogger(logger)
, m_workPath(workPath)
, m_container(container)
{
    m_ddif.disableTransferSyntaxCheck();
    m_ddif.disableFileFormatCheck();
    m_ddif.disableConsistencyCheck();
    m_ddif.disableResolutionCheck();
    m_ddif.enableRetiredSOPClassSupport();
    m_ddif.enableInventMode();
    m_ddif.enableInventPatientIDMode();
    m_ddif.disableMandatoryChecks();
}

SomiDicomDirManager::~SomiDicomDirManager()
{
    // empty
}

OFCondition SomiDicomDirManager::loadDicomdir(const std::string& doc_path, const std::string& app_profile)
{
    _local_resource_manager res_man(*this);
    m_container->lock(doc_path);
    res_man.addFinalizer("unlock",
        [&]()
        {
            m_container->unlock(doc_path);
        });
    auto doc = doc_path + "/" + DICOMDIR_DEFAULT_NAME;

    auto cond = m_container->documentExists(doc);
    if (cond.bad())
    {
        cond = newDicomdir(doc_path, app_profile);
        if (cond.bad())
        {
            _somiVLOG_ERR("deDicomDirManager::loadDicomdir newDicomdir failed: %s", cond.text());
            return cond;
        }
        res_man.removeFinalizer("unlock");
        return EC_Normal;
    }

    cond = m_container->beginDocument(doc, SomiContainer::Mode::Read);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir m_container->beginDocument failed: %s", cond.text());
        return cond;
    }

    res_man.addFinalizer("end_doc",
        [&]()
        {
            m_container->endDocument();
        });

    size_t sz = 0;
    cond = m_container->readDocumentSize(sz);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir m_container->readDocumentSize failed: %s", cond.text());
        return cond;
    }

    if (sz == 0)
    {
        _somiLOG_ERR("deDicomDirManager::loadDicomdir m_container->readDocumentSize returned sz=0");
        return EC_CorruptedData;
    }

    cond = generateTmpDicomdirPath();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir generateTmpDirPath failed: %s", cond.text());
        return cond;
    }

    res_man.addFinalizer("rm_dir",
        [&]()
        {
            removeTmpDicomdirPath();
        });

    const std::string dicomdir = m_dicomdir_path + std::filesystem::path::preferred_separator + DICOMDIR_DEFAULT_NAME;
    std::ofstream f(dicomdir, std::ios::binary);
    if (!f)
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir fopen failed: %s", strerror(errno));
        return EC_CantOpenFileForW;
    }

    cond = m_container->readDocument(f);
    f.close();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir m_container->readDocument failed: %s", cond.text());
        return cond;
    }

    DicomDirInterface::E_ApplicationProfile profile = toAppProfile(app_profile);
    _somiVLOG_DEBUG("deDicomDirManager::loadDicomdir profile: [%s]->%d", app_profile.c_str(), profile);
    cond = m_ddif.updateDicomDir(profile, dicomdir);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir m_ddif->updateDicomDir failed: %s", cond.text());
        somi::fsutil::removeFileDir(dicomdir);
        return cond;
    }

    res_man.removeFinalizer("end_doc");
    cond = m_container->endDocument();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::loadDicomdir m_container->endDocument failed: %s", cond.text());
        return cond;
    }

    m_doc_path = doc_path;
    res_man.removeFinalizer("rm_dir");
    res_man.removeFinalizer("unlock");
    return EC_Normal;
}

OFCondition SomiDicomDirManager::addFileToDicomdir(DcmDataset* dataset, const std::string& target_file)
{
    const auto dicomdir_entry_path
        = DATA_DIR + std::filesystem::path::preferred_separator + target_file;  // target_file can contain path

    if (target_file.find("/") != std::string::npos)
    {
        auto pos = dicomdir_entry_path.rfind("/");
        auto dir = m_dicomdir_path + std::filesystem::path::preferred_separator + dicomdir_entry_path.substr(0, pos);
        if (!somi::fsutil::pathExists(dir, 2 /* only dir */))
        {
            if (!somi::fsutil::makeDirectory(dir + std::filesystem::path::preferred_separator))
            {
                _somiVLOG_ERR("deDicomDirManager::addFileToDicomdir makeDirectory failed: [%s]", dir.c_str());
                return EC_CantCreateDirectory;
            }
        }
    }

    {
        // создаём класс работы с файлом без копирования данных
        // TODO: решить вопрос с наполнением MetaInfo
        somi::dicom::DcmFileFormatHolder dff(dataset);

        // stream scope
        auto tmp_file_name = m_dicomdir_path + std::filesystem::path::preferred_separator + dicomdir_entry_path;
        std::ofstream f(tmp_file_name, std::ios::binary);
        if (!f.is_open())
        {
            _somiVLOG_ERR("deDicomDirManager::addFileToDicomdir fopen [%s] failed: %s", tmp_file_name.c_str(), strerror(errno));
            return EC_CantOpenFileForW;
        }
        SomiDcmStdOutputStream dcm_ostream(f);
        DcmWriteCache wcache;
        dff.transferInit();
        auto cond = dff.write(dcm_ostream,
            dff.getDataset()->getCurrentXfer(),
            EET_ExplicitLength,
            &wcache,
            EGL_recalcGL,
            EPD_noChange,
            0,
            0,
            0,
            EWM_updateMeta);
        dff.transferEnd();
        if (f.fail())
        {
            _somiVLOG_ERR(
                "deDicomDirManager::addFileToDicomdir write to [%s] failed: %s", tmp_file_name.c_str(), strerror(errno));
            return EC_CantWriteToFile;
        }
        if (cond.bad())
        {
            _somiVLOG_ERR("deDicomDirManager::addFileToDicomdir study->write failed: %s", cond.text());
            return cond;
        }
    }

    auto cond = m_ddif.addDicomFile(dicomdir_entry_path, m_dicomdir_path);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::addFileToDicomdir m_ddif->addDicomFile failed: %s", cond.text());
        return cond;
    }

    auto dir = m_dicomdir_path + std::filesystem::path::preferred_separator + DATA_DIR;
    if (!somi::fsutil::removeFileDir(dir))
    {
        _somiVLOG_ERR("deDicomDirManager::addFileToDicomdir remove_all failed: [%s]", dir.c_str());
        return EC_CantDeleteFile;
    }

    return EC_Normal;
}

OFCondition SomiDicomDirManager::saveDicomdir()
{
    _local_resource_manager res_man(*this);
    res_man.addFinalizer("unlock",
        [&]()
        {
            m_container->unlock(m_doc_path);
        });

    const std::string dicomdir = m_dicomdir_path + std::filesystem::path::preferred_separator + DICOMDIR_DEFAULT_NAME;
    if (!somi::fsutil::pathExists(m_dicomdir_path, 2 /* only path */))
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir m_dicomdir_path does not exist [%s]", m_dicomdir_path.c_str());
        return EC_FileNotFound;
    }

    res_man.addFinalizer("rm_dir",
        [&]()
        {
            removeTmpDicomdirPath();
        });

    auto cond = m_ddif.writeDicomDir(EET_ExplicitLength, EGL_withoutGL);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir m_ddif->writeDicomDir failed: %s", cond.text());
        return cond;
    }

    auto f = std::ifstream(dicomdir, std::ios::binary);
    if (!f)
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir fopen failed: %s", strerror(errno));
        cond = EC_CantOpenFileForR;
        return cond;
    }

    cond = m_container->beginDocument(m_doc_path + "/" + DICOMDIR_DEFAULT_NAME, SomiContainer::Mode::Write);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir m_container->beginDocument failed: %s", cond.text());
        return cond;
    }

    res_man.addFinalizer("end_doc",
        [&]()
        {
            m_container->endDocument();
        });

    cond = EC_Normal;

    cond = m_container->storeDocument(f);
    f.close();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir m_container->storeDocument failed: %s", cond.text());
        return cond;
    }

    res_man.removeFinalizer("end_doc");
    cond = m_container->endDocument();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir m_container->endDocument failed: %s", cond.text());
        return cond;
    }

    res_man.removeFinalizer("rm_dir");
    cond = removeTmpDicomdirPath();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::saveDicomdir removeTmpDirPath failed: %s", cond.text());
        return cond;
    }

    return EC_Normal;
}

OFCondition SomiDicomDirManager::newDicomdir(const std::string& doc_path, const std::string& app_profile)
{
    auto cond = generateTmpDicomdirPath();
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::newDicomdir generateTmpDirPath failed: %s", cond.text());
        return cond;
    }
    DicomDirInterface::E_ApplicationProfile profile = toAppProfile(app_profile);
    _somiVLOG_DEBUG("deDicomDirManager::newDicomdir profile: [%s]->%d", app_profile.c_str(), profile);
    cond = m_ddif.createNewDicomDir(
        profile, m_dicomdir_path + std::filesystem::path::preferred_separator + DICOMDIR_DEFAULT_NAME, FILE_SET);
    if (cond.bad())
    {
        _somiVLOG_ERR("deDicomDirManager::newDicomdir m_ddif->createNewDicomDir failed: %s", cond.text());
        removeTmpDicomdirPath();
        return cond;
    }
    m_doc_path = doc_path;
    return EC_Normal;
}

OFCondition SomiDicomDirManager::generateTmpDicomdirPath()
{
    auto tmp_dir = somi::fsutil::getTempFileName(m_workPath);
    auto tmp_data_dir = somi::fsutil::addElementToFilePath(tmp_dir, DATA_DIR);  // we also create DATA subdir
    if (!somi::fsutil::makeDirectory(tmp_data_dir + std::filesystem::path::preferred_separator))
    {
        _somiVLOG_ERR("deDicomDirManager::generateTmpDicomdirPath failed to create dir [%s]", tmp_data_dir.c_str());
        return EC_CantCreateDirectory;
    }
    m_dicomdir_path = tmp_dir;
    return EC_Normal;
}

OFCondition SomiDicomDirManager::removeTmpDicomdirPath()
{
    if (m_dicomdir_path.empty())
    {
        return EC_Normal;
    }

    auto removed
        = (!somi::fsutil::pathExists(m_dicomdir_path, 2 /* only dir */) || somi::fsutil::removeFileDir(m_dicomdir_path));
    if (removed)
    {
        m_dicomdir_path.clear();
        return EC_Normal;
    }
    _somiVLOG_ERR("deDicomDirManager::removeTmpDicomdirPath pathExists or removeFileDir failed: [%s]", m_dicomdir_path.c_str());
    return EC_CantDeleteDirectory;
}
