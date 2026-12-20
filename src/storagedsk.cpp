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

#include <somi/storagedsk.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcistrmf.h> /* for class DcmInputFileStream */
#include <dcmtk/dcmdata/dcspchrs.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/sysutils.h>
#include <somi/utils/fmt.h>
#include <somi/dicom/utils.h>
#include <somi/intldsi.h>
#include <somi/crypto/hashes.h>
#include <somi/dataobj.h>
#include <somi/hl7/message.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofchrenc.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/oftime.h>
#include <dcmtk/ofstd/oftypes.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <somi/dicom/path.h>
#include <somi/dsi.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/storagebase.h>
#include <somi/utils/list.h>
#include <fstream>
#include <filesystem>
#include <exception>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

class DcmItem;

using namespace std::literals;

using namespace std::literals::string_view_literals;

// storage
bool SomiStorageDisk::open(
    bool create_folders, const std::string& path, const std::string& datasetPath, const std::string& metadataPath)
{
    m_path = path;
    somi::fsutil::addPathDelimiter(m_path);

    if (!datasetPath.empty())
    {
        m_datasetPath = datasetPath;
        somi::fsutil::addPathDelimiter(m_datasetPath);
    }
    else
    {
        m_datasetPath = m_path + std::string("studiesh") + std::filesystem::path::preferred_separator;
    }

    if (!metadataPath.empty())
    {
        m_metadataPath = metadataPath;
        somi::fsutil::addPathDelimiter(m_metadataPath);
    }
    else
    {
        m_metadataPath = m_path + std::string("studiesh") + std::filesystem::path::preferred_separator;
    }

    _somiLOG_INFO("Checking incoming folder...");

    std::string filePath = m_path + "incoming" + std::filesystem::path::preferred_separator;
    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create incoming folder %s", filePath.c_str());

                // just notify for now, mb we need read/only access
                //		return false;
            }
        }
    }

    _somiLOG_INFO("Checking dataset paths...");
    if (!somi::fsutil::pathExists(m_datasetPath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(m_datasetPath))
            {
                _somiVLOG_ERR("failed to create dataset folder %s", m_datasetPath.c_str());
                return false;
            }
        }
    }

    if (!somi::fsutil::pathExists(m_metadataPath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(m_metadataPath))
            {
                _somiVLOG_ERR("failed to create meta dataset folder %s", m_metadataPath.c_str());
                return false;
            }
        }
    }

    filePath = m_path + "upload" + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create upload folder %s", filePath.c_str());
            }
        }
    }

    filePath = m_path + "hl7" + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create hl7 folder %s", filePath.c_str());
            }
        }
    }

    filePath = m_path + "hl7queue" + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create hl7 queue folder %s", filePath.c_str());
            }
        }
    }

    filePath = m_path + "hl7route" + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create hl7 route folder %s", filePath.c_str());
            }
        }
    }

    filePath = m_path + "orders" + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(filePath))
    {
        if (create_folders)
        {
            if (!somi::fsutil::makeDirectory(filePath))
            {
                _somiVLOG_ERR("failed to check/create worklist orders folder %s", filePath.c_str());
            }
        }
    }

    return true;
}

std::string SomiStorageDisk::calcStudyPathOld1(const std::string& uid) const
{
    return somi::fsutil::addElementToFilePath(
        m_path, std::string("studies") + std::filesystem::path::preferred_separator + SomiStorageStudyDisk::uidToName(uid));
}

std::string SomiStorageDisk::calcStudyDatasetPath(const std::string& uid) const
{
    char s[32];

    // calculate hash id based on study instance uid, lets be a very optimistic and allow 32768 * 512 studies
    sprintf(s, "%03u", SuperFastHash(uid.c_str(), uid.length()) % 512);

    std::string studyPath;

    // use new dataset path for dataset
    studyPath = somi::fsutil::addElementToFilePath(
        m_datasetPath, std::string(s) + std::filesystem::path::preferred_separator + SomiStorageStudyDisk::uidToName(uid));

    return studyPath;
}

std::string SomiStorageDisk::calcStudyMetadataPath(const std::string& uid) const
{
    char s[32];

    // calculate hash id based on study instance uid, lets be a very optimistic and allow 32768 * 512 studies
    sprintf(s, "%03u", SuperFastHash(uid.c_str(), uid.length()) % 512);

    std::string studyPath;

    // use new metadata path for metadata
    studyPath = somi::fsutil::addElementToFilePath(
        m_metadataPath, std::string(s) + std::filesystem::path::preferred_separator + SomiStorageStudyDisk::uidToName(uid));

    return studyPath;
}

std::string SomiStorageDisk::calcWorkitemPath(const std::string& uid, bool check_old_schemas) const
{
    char s[32];

    sprintf(s, "%03u", SuperFastHash(uid.c_str(), uid.length()) % 512);

    std::string path = getWorklistPath() + s + std::filesystem::path::preferred_separator;

    if (check_old_schemas)
    {
        std::string uid_path = SomiStorageStudyDisk::uidToName(uid);

        // workaround for old routers
        if (!somi::fsutil::pathExists(path + uid_path + ".dsi"))
        {
            std::string old_schema_workitem_path = getWorklistPath() + uid_path + ".dsi";

            if (somi::fsutil::pathExists(old_schema_workitem_path))
            {
                return getWorklistPath();
            }
        }
    }
    return path;
}

DcmInputStream* SomiStorageDisk::getObjectStream(const std::string& studyUid, const std::string& objectUid) const
{
    std::string filename;

    std::string uid_path = SomiStorageStudyDisk::uidToName(objectUid);

    filename = calcStudyDatasetPath(studyUid) + std::filesystem::path::preferred_separator + uid_path + ".dcm";
    if (!OFStandard::fileExists(filename))
    {
        filename = calcStudyPathOld1(studyUid) + std::filesystem::path::preferred_separator + uid_path + ".dcm";
        if (!OFStandard::fileExists(filename))
            return NULL;
    }
    return new DcmInputFileStream(filename);
}

bool SomiStorageDisk::loadListOfStudies(somi::list& list) const
{
    std::string path = somi::fsutil::addElementToFilePath(m_path, "studies/");

    // char *name, *value;
    std::vector<std::string> files, hashes;

    // read list of files (studies) from old storage layout
    if (somi::fsutil::readDirectory(path, files))
    {
        for (const auto& name : files)
        {
            list.Add(name, path + name, true);
        }
    }

    path = m_datasetPath;

    // read list of files (studies) from new hashed storage layout
    if (somi::fsutil::readDirectory(path, hashes))
    {
        for (const auto& name : hashes)
        {
            std::string hash_path = path + name + std::filesystem::path::preferred_separator;

            if (somi::fsutil::readDirectory(hash_path, files))
            {
                for (const auto& name2 : files)
                {
                    list.Add(name2, hash_path + name2, true);
                }
            }
        }
    }
    else
    {
        _somiVLOG_ERR("Unable to scan folder %s", path.c_str());
    }

    return true;
}

bool SomiStorageDisk::loadListOfWorkitems(somi::list& list) const
{
    std::string path = getWorklistPath();

    std::vector<std::string> files;

    // read list of files (studies) from old storage layout
    if (somi::fsutil::readDirectoryRecursively(path, files))
    {
        std::string fext = ".dsi";

        for (const auto& fileName : files)
        {
            if (fileName.rfind(fext) == (fileName.length() - 4))
            {
                size_t dpos = fileName.rfind(std::filesystem::path::preferred_separator);

                if (dpos != std::string::npos)
                {
                    list.Add(fileName.substr(dpos + 1, fileName.length() - dpos - 5), fileName, true);
                }
            }
        }
    }
    else
    {
        _somiVLOG_ERR("Unable to scan folder %s", path.c_str());
    }

    return true;
}

std::string SomiStorageDisk::getIncomingPath() const
{
    return m_path + "incoming" + std::filesystem::path::preferred_separator;
}

std::string SomiStorageDisk::getWorklistPath() const
{
    return m_path + "orders" + std::filesystem::path::preferred_separator;
}

OFCondition SomiStorageDisk::createUPS(
    const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
{
    std::string workitem_path = calcWorkitemPath(SOPInstanceUID, false);
    std::string workitem_filepath = workitem_path + SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi";

    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    if (!somi::fsutil::makeDirectory(workitem_path))
    {
        int errsv = errno;
        _somiVLLOG_ERR(
            cid_log, "Can't create folder '%s', errno=%d, errstr=%s", workitem_path.c_str(), errsv, deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    if (!obj.write(workitem_filepath, true, true).good())
    {
        int errsv = errno;
        _somiVLLOG_ERR(cid_log,
            "Can't write workitem '%s', errno=%d, errstr=%s",
            workitem_filepath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    _somiVLLOG_INFO(cid_log, "New Worklist item %s (%s) has been created", SOPInstanceUID.c_str(), workitem_filepath.c_str());
    _somiVLLOG_DEBUG(cid_log, "Workitem %s: %s", SOPInstanceUID.c_str(), obj.toString().c_str());

    return EC_Normal;
}

OFCondition SomiStorageDisk::updateUPS(
    const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    std::string workitem_path = calcWorkitemPath(SOPInstanceUID, true);
    std::string workitem_filepath = workitem_path + SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi";

    somi::dsi::node dsi;

    if (!dsi.read(workitem_filepath, true).good())
    {
        int errsv = errno;
        _somiVLLOG_ERR(cid_log,
            "Can't load workitem '%s', errno=%d, errstr=%s",
            workitem_filepath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    std::string workitemSOPClassUID = dsi.findString(0x00080016, "");

    dsi.copy(obj, NULL, false, true);

    if (workitemSOPClassUID.length())
    {
        // restore workitem sop class uid if it was set before
        dsi.add(0x00080016, workitemSOPClassUID);
    }
    else
    {
        // if not set remove it
        dsi.remove(0x00080016);
    }
    // don't permit to change workitem uid
    dsi.add(0x00080018, SOPInstanceUID);

    if (!dsi.write(workitem_filepath, true, true).good())
    {
        int errsv = errno;
        _somiVLLOG_ERR(cid_log,
            "Can't update workitem '%s', errno=%d, errstr=%s",
            workitem_filepath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    _somiVLLOG_INFO(
        cid_log, "Existing Worklist item %s (%s) has been updated", SOPInstanceUID.c_str(), workitem_filepath.c_str());
    _somiVLLOG_DEBUG(cid_log, "Workitem %s: %s", SOPInstanceUID.c_str(), dsi.toString().c_str());

    return EC_Normal;
}

OFCondition SomiStorageDisk::retrieveUPS(
    const somi::net::DicomSession& session, const std::string& SOPInstanceUID, somi::dsi::node& result)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    std::string workitem_path = calcWorkitemPath(SOPInstanceUID, true);
    std::string workitem_filepath = workitem_path + SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi";

    if (!result.read(workitem_filepath, true).good())
    {
        int errsv = errno;
        _somiVLLOG_ERR(cid_log,
            "Can't load workitem '%s', errno=%d, errstr=%s",
            workitem_filepath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    // dicom standard is not allow to retrieve (0008,0016) and (0008,0018) using UPS C-GET
    result.remove(0x00080016);
    result.remove(0x00080018);

    _somiVLLOG_INFO(
        cid_log, "Existing Worklist item %s (%s) has been retrieved", SOPInstanceUID.c_str(), workitem_filepath.c_str());

    return EC_Normal;
}

OFCondition SomiStorageDisk::deleteUPS(const somi::net::DicomSession& session, const std::string& SOPInstanceUID)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    std::string workitem_path = calcWorkitemPath(SOPInstanceUID, true);
    std::string workitem_filepath = workitem_path + SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi";

    if (::unlink(workitem_filepath.c_str()))
    {
        int errsv = errno;
        _somiVLLOG_ERR(cid_log,
            "Can't remove workitem '%s', errno=%d, errstr=%s",
            workitem_filepath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        return EC_InternalError;
    }

    _somiVLLOG_INFO(
        cid_log, "Existing Worklist item %s (%s) has been deleted", SOPInstanceUID.c_str(), workitem_filepath.c_str());

    return EC_Normal;
}

OFCondition SomiStorageDisk::addHL7Message(
    const std::string& uid, const somi::net::HL7Session& session, const somi::hl7::Message& msg)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    const std::string hl7FilePath = getHL7FilePathByUid(uid);
    const std::string hl7MetaPath = getHL7MetadataFilePathByUid(uid);

    if (somi::fsutil::pathExists(hl7FilePath))
    {
        _somiVLLOG_ERR(cid_log, "Can't add HL7 message file '%s' - it is already exists", hl7FilePath.c_str());
        return EC_IllegalCall;
    }

    if (somi::fsutil::pathExists(hl7MetaPath))
    {
        _somiVLLOG_ERR(cid_log, "Can't add HL7 message meta file '%s' - it is already exists", hl7MetaPath.c_str());
        return EC_IllegalCall;
    }

    try
    {
        std::ofstream file(hl7FilePath, std::ios::binary);
        if (!file.is_open())
        {
            _somiVLLOG_ERR(cid_log, "Can't open HL7 message file %s", hl7FilePath.c_str());
            return EC_InternalError;
        }

        file << msg.toString();
        if (!file)
        {
            _somiVLLOG_ERR(cid_log, "Can't write HL7 message file %s", hl7FilePath.c_str());
            file.close();
            ::unlink(hl7FilePath.c_str());
            return EC_InternalError;
        }
    }
    catch (const std::exception& e)
    {
        ::unlink(hl7FilePath.c_str());
        return EC_InternalError;
    }

    try
    {
        std::ofstream file(hl7MetaPath, std::ios::binary);
        if (!file.is_open())
        {
            _somiVLLOG_ERR(cid_log, "Can't open HL7 message meta file %s", hl7MetaPath.c_str());
            return EC_InternalError;
        }

        // file << session;
        if (!file)
        {
            _somiVLLOG_ERR(cid_log, "Can't write HL7 message meta file %s", hl7MetaPath.c_str());
            file.close();
            ::unlink(hl7FilePath.c_str());
            ::unlink(hl7MetaPath.c_str());
            return EC_InternalError;
        }
    }
    catch (const std::exception& e)
    {
        ::unlink(hl7FilePath.c_str());
        ::unlink(hl7MetaPath.c_str());
        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition SomiStorageDisk::loadHL7Message(const std::string& uid, std::string& msg)
{
    const std::string hl7FilePath = getHL7FilePathByUid(uid);

    if (!somi::fsutil::pathExists(hl7FilePath))
    {
        _somiVLOG_ERR("HL7 message file '%s' does not exist", hl7FilePath.c_str());
        return EC_IllegalCall;
    }

    try
    {
        std::ifstream file(hl7FilePath, std::ios::binary);
        if (!file.is_open())
        {
            _somiVLOG_ERR("Can't open HL7 message file %s", hl7FilePath.c_str());
            return EC_InternalError;
        }

        std::streamsize file_size;
        file.seekg(0, std::ios::end);
        file_size = file.tellg();
        file.seekg(0, std::ios::beg);
        if (file_size < 0)
        {
            _somiVLOG_ERR("Can't get HL7 message file size %s", hl7FilePath.c_str());
            return EC_InternalError;
        }

        std::string buffer(static_cast<size_t>(file_size), '\0');
        file.read(buffer.data(), file_size);

        if (!file)
        {
            _somiVLOG_ERR("Can't read HL7 message file %s", hl7FilePath.c_str());
            return EC_InternalError;
        }
        msg = std::move(buffer);
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Can't read HL7 message file %s, %s", hl7FilePath.c_str(), e.what());
        return EC_InternalError;
    }
    return EC_Normal;
}

OFCondition SomiStorageDisk::getHL7Message(const std::string& uid, somi::hl7::Message& msg)
{
    std::string str;

    OFCondition cond = loadHL7Message(uid, str);
    if (cond.bad())
        return cond;

    try
    {
        if (!msg.set(str))
        {
            _somiVLOG_ERR("Can't get HL7 message %s", uid.c_str());
            return EC_InternalError;
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Can't get HL7 message: %s", e.what());
        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition SomiStorageDisk::getHL7MessageMeta(
    [[maybe_unused]] const std::string& uid, [[maybe_unused]] somi::net::HL7Session& session)
{
    // const std::string hl7MetaFilePath = getHL7MetadataFilePathByUid(uid);

    return EC_NotYetImplemented;
}

OFCondition SomiStorageDisk::updateHL7Message(
    [[maybe_unused]] const std::string& uid, [[maybe_unused]] const somi::hl7::Message& msg)
{
    return EC_NotYetImplemented;
}

OFCondition SomiStorageDisk::deleteHL7Message(const std::string& uid)
{
    bool success = true;

    const std::string hl7FilePath = getHL7FilePathByUid(uid);
    if (::unlink(hl7FilePath.c_str()))
    {
        int errsv = errno;
        _somiVLOG_ERR(
            "Can't remove HL7 message file '%s', errno=%d, errstr=%s", hl7FilePath.c_str(), errsv, deStrerror(errsv).c_str());
        success = false;
    }

    const std::string hl7MetaPath = getHL7MetadataFilePathByUid(uid);
    if (::unlink(hl7MetaPath.c_str()))
    {
        int errsv = errno;
        _somiVLOG_ERR("Can't remove HL7 message meta file '%s', errno=%d, errstr=%s",
            hl7MetaPath.c_str(),
            errsv,
            deStrerror(errsv).c_str());
        success = false;
    }

    return success ? EC_Normal : EC_InternalError;
}

std::string SomiStorageDisk::getHL7FilePathByUid(const std::string& messageUid)
{
    char hl7StorageHash[8];
    sprintf(hl7StorageHash, "%03u", SuperFastHash(messageUid.c_str(), messageUid.length()) % 512);
    const std::string hl7FolderPath = getStoragesPath() + getName() + std::filesystem::path::preferred_separator + "hl7"
        + std::filesystem::path::preferred_separator + hl7StorageHash + std::filesystem::path::preferred_separator;
    if (!somi::fsutil::pathExists(hl7FolderPath, 2))
    {
        if (!somi::fsutil::makeDirectory(hl7FolderPath))
        {
            _somiVLOG_ERR("Failed to make directory %s", hl7FolderPath.c_str());
            return std::string();
        }
    }

    const std::string hl7FileName = messageUid + ".hl7";
    const std::string hl7FilePath = hl7FolderPath + hl7FileName;

    return hl7FilePath;
}

std::string SomiStorageDisk::getHL7MetadataFilePathByUid(const std::string& messageUid)
{
    char hl7StorageHash[8];
    sprintf(hl7StorageHash, "%03u", SuperFastHash(messageUid.c_str(), messageUid.length()) % 512);
    const std::string hl7FolderPath = getStoragesPath() + getName() + std::filesystem::path::preferred_separator + "hl7"
        + std::filesystem::path::preferred_separator + hl7StorageHash + std::filesystem::path::preferred_separator;
    if (!somi::fsutil::pathExists(hl7FolderPath, 2))
    {
        if (!somi::fsutil::makeDirectory(hl7FolderPath))
        {
            _somiVLOG_ERR("Failed to make directory %s", hl7FolderPath.c_str());
            return std::string();
        }
    }

    const std::string hl7FileName = messageUid + ".meta";
    const std::string hl7FilePath = hl7FolderPath + hl7FileName;

    return hl7FilePath;
}

// storage image
SomiStorageImageDisk::SomiStorageImageDisk(const std::string& SOPInstanceUID, const somi::dsi::node* data)
: SomiStorageImage(SOPInstanceUID, data)
{
}

SomiStorageImageDisk::SomiStorageImageDisk(const std::string& SOPInstanceUID, const DcmFileFormat* data)
: SomiStorageImage(SOPInstanceUID, data)
{
}

SomiStorageImageDisk::~SomiStorageImageDisk()
{
}

void SomiStorageImageDisk::release()
{
    SomiStorageImage::release();

    m_path_dsi.clear();
    m_path_dicom.clear();
}

SomiStorageImageDisk::SomiStorageImageDisk(const SomiStorageImageDisk& that)
: SomiStorageImage(that)
, m_path_dicom(that.m_path_dicom)
, m_path_dsi(that.m_path_dsi)
{
}

// disk study
SomiStorageStudyDisk::SomiStorageStudyDisk(std::string uid, std::string def_charset)
: SomiStorageStudy(uid, def_charset)
, m_timestamp(0)
, m_db_changed(0)
, m_inmemory_db_timestamp(0)
, m_num_db_changes(0)
, m_routed(false)
, m_onhold(0)
, m_dicom_size(0)
{
}

SomiStorageStudyDisk::~SomiStorageStudyDisk()
{
}

std::string SomiStorageStudyDisk::getIndexFilePath() const
{
    return somi::fsutil::addElementToFilePath(m_metadataPath, "index.dsi");
}

std::string SomiStorageStudyDisk::getIndexInstanceUid() const
{
    std::string uid;

    if (m_index)
    {
        m_index->find(0x00080018, uid);
    }
    return uid;
}

// encode input uid to secure path name
// allow 0..9, . , a..z, A..Z
// encode other characters using hex number
std::string SomiStorageStudyDisk::SomiStorageStudyDisk::uidToName(std::string_view SOPInstanceUID)
{
    return somi::fsutil::encodeUidToFileName(SOPInstanceUID);
}

// decode result of SomiStorageStudyDisk::uidToName() function back to normal uid
std::string SomiStorageStudyDisk::nameToUid(std::string_view FileName)
{
    return somi::fsutil::decodeFileNameToUid(FileName);
}

bool SomiStorageStudyDisk::create(const somi::net::DicomSession& session,
    const std::string& datasetPath,
    const std::string& metadataPath,
    DcmFileFormat* dff,
    const somi::list& data_params)
{
    std::string str;

    m_datasetPath = datasetPath;
    somi::fsutil::addPathDelimiter(m_datasetPath);
    m_metadataPath = metadataPath;
    somi::fsutil::addPathDelimiter(m_metadataPath);

    if (isReadOnly())
    {
        _somiLOG_ERR("Can't create study in read-only mode");
        return false;
    }

    if (somi::fsutil::pathExists(m_datasetPath))
    {
        _somiVLOG_WARN("Creating new study but path '%s' already exists", m_datasetPath.c_str());
    }

    if (!somi::fsutil::makeDirectory(m_datasetPath))
    {
        int errsv = errno;
        _somiVLOG_ERR("Can't create folder '%s', errno=%d, errstr=%s", m_datasetPath.c_str(), errsv, deStrerror(errsv).c_str());
        return false;
    }

    if (m_metadataPath != m_datasetPath)
    {
        if (somi::fsutil::pathExists(m_metadataPath))
        {
            _somiVLOG_WARN("Creating new study but path '%s' already exists", m_metadataPath.c_str());
        }

        if (!somi::fsutil::makeDirectory(m_metadataPath))
        {
            int errsv = errno;
            _somiVLOG_ERR(
                "Can't create folder '%s', errno=%d, errstr=%s", m_metadataPath.c_str(), errsv, deStrerror(errsv).c_str());
            return false;
        }
    }

    m_index = std::make_unique<somi::dsi::node>();

    if (!dff || !dff->getDataset())
    {
        m_index->create();
    }
    else
    {
        if (m_index->createFromDataset(dff->getDataset()).good())
        {
            m_timestamp = getTimeMilliseconds();
            m_index->add64("created"sv, m_timestamp);
        }
        DcmItem* metaInfo = dff->getMetaInfo();
        if (metaInfo)
            m_index->addFromDataset(metaInfo);
        // refresh study uid
        if (m_uid.length() == 0)
        {
            if (m_index->find(0x0020000d, str))
            {
                m_uid = str;
            }
        }
    }

    m_index->add64("cid"sv, session.cid());
    m_index->add("caller"sv, session.callingAddress().toString());
    m_index->add("callee"sv, session.calledAddress().toString());

    if (!data_params.IsEmpty())
    {
        std::string_view name, value;

        data_params.Start();
        while (data_params.Next(name, value))
        {
            m_index->add(name, value);
        }
    }

    changeIndex();

    return flushIndex();
}

bool SomiStorageStudyDisk::reindex()
{
    bool reindexed = false;
    std::vector<std::string> files;

    if (!m_index)
        m_index = std::make_unique<somi::dsi::node>();
    else
        m_index->close();

    if (somi::fsutil::readDirectory(m_metadataPath, files))
    {
        _somiVLOG_INFO("reindexing from folder %s : %u files", m_metadataPath.c_str(), static_cast<unsigned int>(files.size()));

        for (const auto& name : files)
        {
            std::string fullFileName = somi::fsutil::addElementToFilePath(m_metadataPath, name);
            std::string file_ext = somi::fsutil::extractFileExt(name);

            if (file_ext == "dsi")
            {
                somi::dsi::node index;

                if (index.read(fullFileName, true).good())
                {
                    std::string str;

                    *m_index = index;

                    m_timestamp = getTimeMilliseconds();
                    m_index->add64("created"sv, m_timestamp);

                    if (m_index->find(0x0020000d, str))
                    {
                        m_uid = str;
                    }
                    else
                    {
                        m_uid = "";
                    }
                    reindexed = true;
                    break;
                }
            }
        }
    }
    else
    {
        _somiVLOG_ERR("Unable to scan folder %s, reindex failed", m_metadataPath.c_str());

        return false;
    }

    if (!reindexed)
    {
        _somiVLOG_ERR("Unable to reindex study from path %s (no objects?)", m_metadataPath.c_str());
        return false;
    }

    changeIndex();

    return flushIndex(true);
}

bool SomiStorageStudyDisk::replaceDicomIndex(DcmFileFormat* dff)
{
    if (isReadOnly())
    {
        _somiLOG_ERR("Can't replace study root object in r/o mode");
        return false;
    }

    somi::dsi::node old_index(*m_index);

    DcmDataset* dset = dff->getDataset();

    if (dset)
    {
        m_index->updateFromDataset(dset);
    }
    else
    {
        _somiLOG_ERR("Can't replace study root object from empty dataset!");
        return false;
    }

    DcmItem* metaInfo = dff->getMetaInfo();
    if (metaInfo)
        m_index->addFromDataset(metaInfo);

    changeIndex();

    if (getStorage())
        getStorage()->updateStudyDbRecord(*this, &old_index);

    return flushIndex();
}

bool SomiStorageStudyDisk::flushChanges()
{
    return flushIndex(true);
}

bool SomiStorageStudyDisk::open(const std::string& datasetPath,
    const std::string& metadataPath,
    bool validateDCM,
    bool validateDSI,
    uint64_t* study_size,
    unsigned int* image_num)
{
    uint64_t study_size_ = 0;
    unsigned int count_ = 0;
    std::vector<std::string> files;

    m_dicom_size = 0;

    m_datasetPath = datasetPath;
    m_metadataPath = metadataPath;

    if (m_datasetPath.empty())
    {
        _somiLOG_ERR("Empty study dataset path");
        return false;
    }

    if (m_metadataPath.empty())
    {
        _somiLOG_ERR("Empty study meta dataset path");
        return false;
    }

    somi::fsutil::addPathDelimiter(m_datasetPath);
    somi::fsutil::addPathDelimiter(m_metadataPath);

    m_index = std::make_unique<somi::dsi::node>();
    if (!m_index->read(getIndexFilePath(), true).good())
    {
        _somiVLOG_ERR("Can't open study index '%s' trying to reindex", getIndexFilePath().c_str());
        if (!reindex())
            return false;
    }
    m_inmemory_db_timestamp = getUpTimeSeconds();
    m_num_db_changes = 0;

    // refresh study uid
    std::string str;

    if (m_index->find(0x0020000d, str))
    {
        m_uid = str;
    }

    m_routed = m_index->findi("routed"sv, 0) != 0;

    m_onhold = static_cast<unsigned int>(m_index->findi("onhold"sv, 0));

    bool imageListChanged = false;
    somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        imageList = m_index->setMap("objects"sv, true, 16);
    }

    if (somi::fsutil::readDirectory(m_datasetPath, files))
    {
        for (const auto& name : files)
        {
            std::string fullFileName = somi::fsutil::addElementToFilePath(m_datasetPath, name);
            bool removeFile = false, countDicomSize = false;
            std::string file_ext = somi::fsutil::extractFileExt(name);

            if (file_ext == "dcm")
            {
                // dicom image. check it
                countDicomSize = true;
                entryCheckResult checkRes
                    = checkEntry(m_datasetPath, m_metadataPath, name, validateDCM, validateDSI, imageList);

                if (checkRes == ecrNormal)
                {
                    count_++;
                }
                else if (checkRes == ecrAdded)
                {
                    count_++;
                    imageListChanged = true;
                }
                else
                {
                    _somiVLOG_ERR("Found bogus image: study %s image file %s", m_uid.c_str(), name.c_str());

                    if (imageList)
                    {
                        std::string imageUID = SomiStorageStudyDisk::nameToUid(somi::fsutil::extractFileName(name));
                        imageList->remove(imageUID);
                        imageListChanged = true;
                        removeFile = true;
                    }
                }
            }
            else if (file_ext == "dsi")
            {
                // skip it
            }
            else
            {
                // remove it!!!
                removeFile = true;
            }

            if (removeFile)
            {
                if (!somi::fsutil::removeFileDir(fullFileName))
                {
                    _somiVLOG_ERR("Unable to remove bogus object %s", fullFileName.c_str());
                }
                else
                {
                    _somiVLOG_INFO("Bogus object %s removed", fullFileName.c_str());
                }
            }
            else
            {
                struct stat st;
                // check file size
                if (!stat(fullFileName.c_str(), &st))
                {
                    if (!(st.st_mode & S_IFDIR))
                    {
                        study_size_ += static_cast<size_t>(st.st_size);
                        if (countDicomSize)
                            m_dicom_size = m_dicom_size + static_cast<size_t>(st.st_size);
                    }
                    else
                    {
                        // subdir ??
                    }
                }
                else
                {
                    // wtf? someone stolen my file!
                }
            }
        }
    }
    else
    {
        _somiVLOG_ERR("Unable to scan folder %s", m_datasetPath.c_str());
    }
    m_timestamp = m_index->findu64("created"sv);

    if (imageListChanged)
    {
        // flush the index file
        flushIndex(true);
    }

    if (study_size)
        *study_size = study_size_;

    if (image_num)
        *image_num = count_;

    return true;
}

SomiStorageStudyDisk::entryCheckResult SomiStorageStudyDisk::checkEntry(const std::string& dcm_path,
    const std::string& dsi_path,
    const std::string& name,
    bool validateDCM,
    bool validateDSI,
    somi::dsi::node* imageList)
{
    std::string dcm_name, dsi_name;
    std::string SOPInstanceUID = SomiStorageStudyDisk::nameToUid(somi::fsutil::extractFileName(name));
    somi::dsi::node imageParams;
    bool addEntry = false;

    if (!SOPInstanceUID.length())
    {
        return ecrFailed;
    }

    if (imageList && !imageList->findStr(SOPInstanceUID))
    {
        // missed image ? lets check and add it
        addEntry = validateDCM = validateDSI = true;
    }

    if (validateDCM || validateDSI)
    {
        dcm_name = somi::fsutil::addElementToFilePath(dcm_path, name);
        dsi_name = somi::fsutil::addElementToFilePath(dsi_path, SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi");
    }

    if (validateDCM)
    {
        DcmFileFormat dfile;

        OFCondition cond = dfile.loadFile(dcm_name.c_str(), EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (!cond.good())
        {
            _somiVLOG_ERR("Can't read dicom file '%s'", dcm_name.c_str());
            return ecrFailed;
        }
        if (addEntry)
        {
            std::string sopClassUID, serieUID, modality;

            DcmDataset* dset = dfile.getDataset();

            if (dset->findAndGetOFString(DCM_SOPClassUID, sopClassUID).bad() || sopClassUID.empty())
            {
                _somiLOG_WARN("Wrong SOP Class UID");
                sopClassUID = "unknown";
            }

            if (dset->findAndGetOFString(DCM_SeriesInstanceUID, serieUID).bad() || serieUID.empty())
            {
                serieUID = "";
            }

            if (dset->findAndGetOFString(DCM_Modality, modality).bad())
            {
                modality = "";
            }

            imageParams.create(16, 128, 512);

            imageParams.add("reindex"sv, 1);
            imageParams.add("sop"sv, sopClassUID);
            // Use getCurrentXfer because of possible changing TS in onRecieve lua script
            imageParams.add("xfr"sv, DcmXfer(dset->getCurrentXfer()).getXferID());
            imageParams.add("ser"sv, serieUID);
            imageParams.add("mod"sv, modality);
            imageParams.add64("crt"sv, getTimeMilliseconds());

            uint64_t fileSize = 0;

            if (somi::fsutil::getFileSize(dcm_name, &fileSize))
            {
                imageParams.add64("s1"sv, fileSize);
            }
            time_t fileMTime = 0;
            if (somi::fsutil::getFileMTime(dcm_name, fileMTime))
            {
                imageParams.add64("t1"sv, static_cast<uint64_t>(fileMTime) * 1000);
            }
        }
    }

    if (validateDSI)
    {
        bool dsi_valid = true;

        FILE* dsiFile = fopen(dsi_name.c_str(), "rb");

        if (dsiFile)
        {
            somi::dsi::node dsi;

            if (!dsi.read(dsi_name, true).good())
            {
                _somiVLOG_ERR("Found bogus DSI %s", dsi_name.c_str());
                dsi_valid = false;
            }
            fclose(dsiFile);
        }
        else
        {
            dsi_valid = false;
        }

        if (!dsi_valid)
        {
            // try to restore
            if (!makeDSIFromDCM(dcm_name, dsi_name))
            {
                // hmm? remove it from database
                _somiVLOG_ERR("Unable to create index file %s from %s", dsi_name.c_str(), dcm_name.c_str());
                somi::fsutil::removeFileDir(dsi_name);
                return ecrFailed;
            }
        }
    }

    if (addEntry)
    {
        somi::dsi::node* imageItem = imageList->findSubStr(SOPInstanceUID);
        if (!imageItem)
            imageItem = imageList->setMap(SOPInstanceUID, true, 16, 128, 512);
        *imageItem = imageParams;
        return ecrAdded;
    }

    return ecrNormal;
}

bool SomiStorageStudyDisk::updateStatus(std::string_view status)
{
    if (status.data() == nullptr)
        return false;

    if (isReadOnly())
        return false;

    std::string prev_status;

    if (!m_index->find("status"sv, prev_status) || prev_status != status)
    {
        if (prev_status == "COMPLETED")
        {
            _somiVLOG_INFO("Unable to change COMPLETED study %s status", m_uid.c_str());
            return false;
        }
        else
        {
            _somiVLOG_INFO("Change study %s status '%s'->'%.*s'",
                m_uid.c_str(),
                prev_status.c_str(),
                static_cast<int>(status.length()),
                status.data());
            m_index->add("status"sv, status);
            changeIndex();
        }
    }

    return true;
}

std::string SomiStorageStudyDisk::getStatus() const
{
    std::string status;

    m_index->find("status"sv, status);

    return status;
}

uint64_t SomiStorageStudyDisk::getSize() const
{
    return m_dicom_size;
}

std::string SomiStorageStudyDisk::pathObject(const std::string& SOPInstanceUID) const
{
    return somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dcm");
}

bool SomiStorageStudyDisk::hasObject(const std::string& SOPInstanceUID, std::string_view SOPClassUID)
{
    if (!m_index)
        return false;

    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
        return false;

    const somi::dsi::node* item = imageList->findSubStr(SOPInstanceUID);
    if (!item)
        // no instance in the list of images
        return false;

    if (!SOPClassUID.empty())
    {
        std::string sopClassUID;

        if (!item->find("sop"sv, sopClassUID))
            return false;

        return sopClassUID == SOPClassUID;
    }

    return true;
}

bool SomiStorageStudyDisk::setCompressed(bool value)
{
    if (isReadOnly())
    {
        return false;
    }

    m_index->add64("compressed"sv, value ? time(NULL) : 0);

    changeIndex();

    return true;
}

bool SomiStorageStudyDisk::setComplete()
{
    if (isReadOnly())
        return false;

    std::string prev_status, status = "COMPLETED";

    if (!m_index->find("status"sv, prev_status) || prev_status != status)
    {
        if (prev_status == status)
        {
            _somiVLOG_INFO("Unable to change COMPLETED study %s status", m_uid.c_str());
            return false;
        }
        else
        {
            _somiVLOG_INFO("Change study %s status '%s'->'%s'", m_uid.c_str(), prev_status.c_str(), status.c_str());
            m_index->add("status"sv, status);
            m_index->add64("completed"sv, getTimeMilliseconds());
            changeIndex();
        }
    }

    return true;
}

bool SomiStorageStudyDisk::resetComplete()
{
    if (isReadOnly())
        return false;

    std::string newStatus = "RESET";

    _somiVLOG_INFO("Reset study %s status '%s'->'%s'", m_uid.c_str(), getStatus().c_str(), newStatus.c_str());
    m_index->add("status"sv, newStatus);
    changeIndex();

    return true;
}

bool SomiStorageStudyDisk::isComplete() const
{
    return getStatus().find("COMPLETE") == 0;
}

bool SomiStorageStudyDisk::getMPPSStatus(const std::string& destUid, std::string& mppsUid, std::string& status)
{
    const somi::dsi::node* mpps = m_index->findSubStr("mpps"sv);
    if (!mpps)
        return false;

    const somi::dsi::node* mpps_dest = mpps->findSubStr(destUid);
    if (!mpps_dest)
        return false;

    return mpps_dest->find("uid"sv, mppsUid) && mpps_dest->find("status"sv, status);
}

bool SomiStorageStudyDisk::setMPPSStatus(const std::string& destUid, const std::string& mppsUid, std::string status)
{
    if (isReadOnly())
        return false;

    somi::dsi::node* mpps = m_index->findSubStr("mpps"sv);
    if (!mpps)
    {
        mpps = m_index->setMap("mpps"sv, true, 16);
    }

    somi::dsi::node* mpps_dest = mpps->findSubStr(destUid);
    if (!mpps_dest)
    {
        mpps_dest = mpps->setMap(destUid, true, 16, 256, 256);
    }

    return mpps_dest->add("uid"sv, mppsUid) && mpps_dest->add("status"sv, status);
}

OFDateTime SomiStorageStudyDisk::getOFDateTimeCreated() const
{
    tm t;
    OFDateTime dt;

    uint64_t created = getDateTimeCreated();
    time_t epoch_time = static_cast<time_t>(created / 1000);

#ifdef HAVE_WINDOWS_H
    if (!localtime_s(&t, &epoch_time))
    {
#else
    if (localtime_r(&epoch_time, &t))
    {
#endif
        dt.setDateTime(static_cast<unsigned int>(t.tm_year) + 1900,
            static_cast<unsigned int>(t.tm_mon) + 1,
            static_cast<unsigned int>(t.tm_mday),
            static_cast<unsigned int>(t.tm_hour),
            static_cast<unsigned int>(t.tm_min),
            t.tm_sec + static_cast<double>(created - static_cast<uint64_t>(epoch_time) * 1000) / 1000.0,
            OFTime::getLocalTimeZone());
    }

    return dt;
}

OFDateTime SomiStorageStudyDisk::getOFDateTimeModified() const
{
    tm t;
    OFDateTime dt;

    uint64_t modified = getDateTimeModified();
    time_t epoch_time = static_cast<time_t>(modified / 1000);

#ifdef HAVE_WINDOWS_H
    if (!localtime_s(&t, &epoch_time))
    {
#else
    if (localtime_r(&epoch_time, &t))
    {
#endif
        dt.setDateTime(static_cast<unsigned int>(t.tm_year) + 1900,
            static_cast<unsigned int>(t.tm_mon) + 1,
            static_cast<unsigned int>(t.tm_mday),
            static_cast<unsigned int>(t.tm_hour),
            static_cast<unsigned int>(t.tm_min),
            t.tm_sec + static_cast<double>(modified - static_cast<uint64_t>(epoch_time) * 1000) / 1000.0,
            OFTime::getLocalTimeZone());
    }

    return dt;
}

OFDateTime SomiStorageStudyDisk::getOFDateTimeLastRouted() const
{
    tm t;
    OFDateTime dt;

    uint64_t routed = getDateTimeLastRouted();
    time_t epoch_time = static_cast<time_t>(routed / 1000);

    if (routed)
    {
#ifdef HAVE_WINDOWS_H
        if (!gmtime_s(&t, &epoch_time))
        {
#else
        if (gmtime_r(&epoch_time, &t))
        {
#endif
            dt.setDateTime(static_cast<unsigned int>(t.tm_year) + 1900,
                static_cast<unsigned int>(t.tm_mon) + 1,
                static_cast<unsigned int>(t.tm_mday),
                static_cast<unsigned int>(t.tm_hour),
                static_cast<unsigned int>(t.tm_min),
                t.tm_sec + static_cast<double>(routed - static_cast<uint64_t>(epoch_time) * 1000) / 1000.0,
                0.0);
        }
    }

    return dt;
}

uint64_t SomiStorageStudyDisk::getDateTimeCreated() const
{
    return m_index->findu64("created"sv, 0);
}

uint64_t SomiStorageStudyDisk::getDateTimeModified() const
{
    uint64_t t = m_index->findu64("modified"sv, 0);

    return t ? t : m_index->findu64("created"sv, 0);
}

uint64_t SomiStorageStudyDisk::getDateTimeLastRouted() const
{
    uint64_t last_routed = 0;

    int status = m_index->findi("route_status"sv, -1);
    if (status == 2)
    {
        uint64_t max_finished = 0;
        const somi::dsi::node* route_paths = m_index->findSubStr("route_paths"sv);
        if (route_paths)
        {
            for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
            {
                somi::dsi::str_item* route_item = route_paths->get_str(i);
                const somi::dsi::node* routeItem = itemToNode(route_item);

                if (routeItem)
                {
                    if (routeItem->findString("reason"sv) == "ok")
                    {
                        uint64_t finished = routeItem->findu64("last_t2"sv, 0);
                        if (!finished)
                            finished = routeItem->findu64("finished"sv, 0);
                        if (finished && finished > max_finished)
                            max_finished = finished;
                    }
                }
            }
        }
        last_routed = max_finished;
    }
    return last_routed;
}

uint64_t SomiStorageStudyDisk::getDateTimeCompleted() const
{
    return m_index->findu64("completed"sv, 0);
}

unsigned int SomiStorageStudyDisk::isOnHold() const
{
    return m_onhold;
}

bool SomiStorageStudyDisk::setHold(unsigned int value)
{
    if (m_onhold == value)
        return true;

    if (isReadOnly())
    {
        return false;
    }

    m_onhold = value;

    m_index->add("onhold"sv, static_cast<int>(m_onhold));

    changeIndex();

    return true;
}

unsigned int SomiStorageStudyDisk::getDataDelay(time_t* last_release_time) const
{
    unsigned int max_delay = 0;

    if (last_release_time)
        *last_release_time = 0;

    const somi::dsi::node* filterList = m_index->findSubStr("filter");
    if (!filterList)
    {
        return 0;
    }

    for (unsigned int i = 0; i < filterList->get_num_strs(); i++)
    {
        const somi::dsi::node* filterItem = itemToNode(filterList->get_str(i));

        if (filterItem)
        {
            time_t finished = static_cast<time_t>(filterItem->findu64("finished"sv, 0));

            if (!finished)
            {
                int delay = filterItem->findi("delay", 0);
                if (delay > 0 && static_cast<unsigned int>(delay) > max_delay)
                    max_delay = static_cast<unsigned int>(delay);
            }
            else
            {
                if (last_release_time && (finished > *last_release_time))
                    *last_release_time = finished;
            }
        }
    }

    return max_delay;
}

bool SomiStorageStudyDisk::getRoutingInfo(const std::string& pathUid, SomiStorageRouteParams& params) const
{
    if (!m_index)
        return false;

    // ветка где хранятся списки маршрутов
    const somi::dsi::node* route_paths = m_index->findSubStr("route_paths"sv);
    if (!route_paths)
        return false;

    // ищем заказанный маршрут по идентификатору
    const somi::dsi::node* ritem = route_paths->findSubStr(pathUid);
    if (!ritem)
        return false;

    // время добавления
    uint64_t added = ritem->findu64("added"sv, 0);
    // время завершения
    uint64_t finished = ritem->findu64("finished"sv, 0);

    int64_t data_delay = getDataDelay();
    // значение интервала задержки отправки
    int64_t route_delay = ritem->findi64("delay"sv, 0);

    if (data_delay > route_delay)
        route_delay = data_delay;

    // время создания
    uint64_t created = m_index->findu64("created"sv, 0);
    if (created == 0)
        created = getTimeMilliseconds();

    std::string caller, callee, status;
    int priority;

    // адрес отправителя
    ritem->find("caller"sv, caller, "");
    if (caller.empty()) {
        // как запасной вариант используем адрес оригинального получателя
        m_index->find("callee"sv, caller, "");
    }

    // адресат получения данных
    ritem->find("callee"sv, callee, "");

    ritem->find("reason"sv, status, "");
    priority = ritem->findi("priority"sv, 99);
    if (priority < 0 || priority > 99)
        priority = 99;

    uint64_t route_started = 0;
    uint64_t route_finished = 0;
    uint64_t route_bytes = 0;

    unsigned int images_sent = 0;
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);

    // TODO: very very ineffectively!!!!! rewrite!
    if (imageList)
    {
        for (unsigned int im = 0; im < imageList->get_num_strs(); im++)
        {
            auto imageUid = imageList->get_str_name(imageList->get_str(im));

            if (!imageUid.empty())
            {
                const somi::dsi::node* image_route_info_item = ritem->findSubStr(imageUid);
                if (image_route_info_item)
                {
                    uint64_t image_finish_time = image_route_info_item->findu64("t2"sv);

                    route_bytes += image_route_info_item->findu64("s1"sv);

                    if (image_finish_time)
                    {
                        uint64_t image_start_time = image_route_info_item->findu64("t1"sv);
                        std::string image_route_status = image_route_info_item->findString("s"sv, "ok");

                        if (image_route_status == "ok"sv)
                        {
                            images_sent++;
                        }
                        if (image_finish_time > route_finished)
                            route_finished = image_finish_time;
                        if (!route_started || image_start_time < route_started)
                            route_started = image_start_time;
                    }
                }
            }
        }
    }

    if (!route_started && added)
        route_started = added * 1000;

    if (!route_finished && finished)
        route_finished = finished * 1000;

    params.setType("route");
    params.setCaller(somi::net::Address(caller));
    params.setCallee(somi::net::Address(callee));
    params.setPriority(static_cast<unsigned int>(priority));
    params.setRouteDelay((route_delay > 0) ? static_cast<unsigned int>(route_delay) : 0);
    params.setCreated(created / 1000);
    params.setStarted(route_started / 1000);
    params.setFinished(route_finished / 1000);
    params.setCloseTime(finished);
    if (route_finished > 0)
    {
        params.setTimeSpent(static_cast<unsigned int>((route_finished - route_started) / 1000));
    }
    params.setObjectsSent(images_sent);
    params.setBytesSent(route_bytes);

    return true;
}

bool SomiStorageStudyDisk::getRoutingInfo(std::list<SomiStorageRouteParams>& params) const
{
    if (!m_index)
        return false;

    const somi::dsi::node* route_paths = m_index->findSubStr("route_paths"sv);
    if (route_paths)
    {
        for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
        {
            const somi::dsi::str_item* item = route_paths->get_str(i);
            if (item)
            {
                std::string route_uid{ route_paths->get_str_name(item) };

                SomiStorageRouteParams p(route_uid, "route");

                if (getRoutingInfo(route_uid, p))
                {
                    params.push_back(p);
                }
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::getConnectionInfo(
    const std::function<void(uint64_t cid, const somi::storage::ConnectionInfo& info)>& reader) const
{
    const somi::dsi::node* cids = m_index->findSubStr("cids"sv);
    if (!cids)
    {
        return false;
    }

    for (unsigned int i = 0; i < cids->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = cids->get_str(i);
        const somi::dsi::node* conn = itemToNode(p);

        if (conn)
        {
            try
            {
                std::string cid{ cids->get_str_name(p) };

                reader(std::stoull(cid),
                    somi::storage::ConnectionInfo{ conn->findString("caller"sv),
                        conn->findString("callee"sv),
                        conn->findu64("t1"sv),
                        conn->findu64("t2"sv) });
            }
            catch (const std::exception& e)
            {
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::getObjectReceiveInfo(const std::function<void(
        const std::string& instanceUID, const std::string& seriesUID, const std::list<somi::storage::ObjectReceiveInfo>& info)>&
        reader) const
{
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        return false;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::list<somi::storage::ObjectReceiveInfo> info;

            info.emplace_back(somi::storage::ObjectReceiveInfo{ image->findString("sop"sv),
                image->findString("xfr"sv),
                image->findu64("cid"sv),
                image->findu64("t1"sv),
                image->findu64("t2"sv),
                image->findu64("t3"sv),
                image->findu64("s1"sv) });

            const somi::dsi::node* duplicates = image->findSubStr("dups"sv);
            if (duplicates)
            {
                for (unsigned int j = 0; j < duplicates->get_num_strs(); j++)
                {
                    const somi::dsi::node* image_dup = itemToNode(duplicates->get_str(j));
                    if (image_dup)
                    {
                        info.emplace_back(somi::storage::ObjectReceiveInfo{ image_dup->findString("sop"sv),
                            image_dup->findString("xfr"sv),
                            image_dup->findu64("cid"sv),
                            image_dup->findu64("t1"sv),
                            image_dup->findu64("t2"sv),
                            image_dup->findu64("t3"sv),
                            image_dup->findu64("s1"sv) });
                    }
                }
            }

            std::string imageUid{ imageList->get_str_name(p) };
            reader(imageUid, image->findString("ser"sv), info);
        }
    }

    return true;
}

unsigned int SomiStorageStudyDisk::getRouteStatus() const
{
    unsigned int status = static_cast<unsigned int>(m_index->findi("route_status"sv, 0));

    if (status > 0)
        return status;

    unsigned int cstatus = calculateTransferStatus();

    return cstatus;
}

unsigned int SomiStorageStudyDisk::updateRouteStatus()
{
    unsigned int status = static_cast<unsigned int>(m_index->findi("route_status"sv, 0));

    if (status > 0)
        return status;

    unsigned int cstatus = calculateTransferStatus();

    if (status != cstatus && !isReadOnly())
    {
        m_index->add("route_status"sv, static_cast<int>(cstatus));
        changeIndex();
    }

    return cstatus;
}

unsigned int SomiStorageStudyDisk::getCommitStatus() const
{
    unsigned int status = static_cast<unsigned int>(m_index->findi("commit_status"sv, 0));

    return status;
}

std::string SomiStorageStudyDisk::getStudyDetails() const
{
    std::string studyDetails, str;

    if (!m_index)
        return studyDetails;

    somi::intl::dsi::node cobj;

    cobj.attach(*m_index);
    cobj.initCS(true, OFCharacterEncoding::TransliterateIllegalSequences | OFCharacterEncoding::DiscardIllegalSequences);

    cobj.find(0x00100010, str, "Unknown");
    studyDetails += "Name: " + str;

    cobj.find(0x00100020, str, "");
    if (str.length())
    {
        studyDetails += ", ID: " + str;
    }

    cobj.find(0x00080050, str, "");
    if (str.length())
    {
        studyDetails += ", Acc: " + str;
    }

    return studyDetails;
}

bool SomiStorageStudyDisk::isRouted() const
{
    return m_routed;
}

void SomiStorageStudyDisk::setRouted(bool value)
{
    if (m_routed == value)
        return;

    if (isReadOnly())
    {
        return;
    }

    m_routed = value;

    m_index->add("routed"sv, m_routed ? 1 : 0);

    if (!m_routed)
    {
        int route_status = m_index->findi("route_status"sv, -1);
        int commit_status = m_index->findi("commit_status"sv, -1);

        if (commit_status == 2)
        {
            // fully commited switch to partially, queue will update this status later
            m_index->add("commit_status"sv, 3);
        }

        if (route_status == 2)
        {
            // fully routed switch to partially, queue will update this status later
            m_index->add("route_status"sv, 3);
        }
    }

    changeIndex();
}

bool SomiStorageStudyDisk::makeDSIFromDCM(const std::string& src, const std::string& dst)
{
    somi::dsi::node dsi;

    if (!src.length() || !dst.length())
        return false;

        // make index

#ifndef _DSI_TEST_ENVIRONMENT_
    if (!dsi.createFromDicom(src, ERM_autoDetect, EXS_Unknown, false).good())

#else

    if (!dsi.createFromDicom(src))

#endif
    {
        _somiVLOG_ERR("Unable to make DSI from image object %s", src.c_str());
        return false;
    }
    if (!dsi.write(dst, true).good())
    {
        _somiVLOG_ERR("Unable to write DSI to %s", dst.c_str());
        return false;
    }

    return true;
}

bool SomiStorageStudyDisk::addImage(const somi::net::DicomSession& session,
    const char* path,
    const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    DcmFileFormat* dff,
    const somi::list& data_params,
    somi::dsi::node* image_dsi,
    uint64_t* image_size,
    uint64_t* index_size)
{
    uint64_t dcmFileSize = 0, dsiFileSize = 0;
    std::string dcmFileName, dsiFileName;
    OFCondition cond;
    std::string serieUID, modality;
    DcmFileFormat dfile;
    DcmDataset* dset;
    DcmItem* metaInfo = NULL;
    somi::dsi::node* imageList = NULL;
    bool free_dsi = false;
    uint64_t t1 = 0, t2 = 0;

    if (!m_index)
        return false;

    if (isReadOnly())
    {
        _somiVLOG_ERR("can't add image %s to read-only study %s", m_uid.c_str(), SOPInstanceUID.c_str());
        return false;
    }

    uint64_t timestamp_before_final_image_registration = getTimeMilliseconds();

    if (dff == nullptr)
    {
        if (!path)
        {
            _somiLOG_ERR("storeRequest failed, unable to read dataset from empty path");
            goto failed;
        }
        cond = dfile.loadFile(path, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (cond.bad())
        {
            _somiVLOG_ERR("storeRequest failed, unable to open %s", path);
            goto failed;
        }
        dff = &dfile;
    }

    // cppcheck-suppress nullPointerRedundantCheck
    dset = dff->getDataset();
    if (!dset)
    {
        _somiLOG_ERR("storeRequest failed, empty dataset!");
        goto failed;
    }

    dcmFileName = somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dcm";
    dsiFileName = somi::fsutil::addElementToFilePath(m_metadataPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dsi";

    if (somi::fsutil::pathExists(dcmFileName))
    {
        _somiVLOG_ERR("Image object %s (%s) already exists", SOPInstanceUID.c_str(), dcmFileName.c_str());
        return false;
    }

    if (!path || !somi::fsutil::pathExists(path))
    {
        // determine the transfer syntax which shall be used to write the information to the file
        E_TransferSyntax xfer = dset->getCurrentXfer();

        if (xfer != dset->getOriginalXfer())
        {
            _somiVLOG_DEBUG("Original transfer syntax was changed from [%.*s] to [%.*s]",
                SOMI_FMT_SV(DcmXfer(dset->getOriginalXfer()).getXferName()),
                SOMI_FMT_SV(DcmXfer(xfer).getXferName()));
        }

        // image came as memory dataset
        // we have to store meta header here !!!
        cond = dff->saveFile(dcmFileName.c_str(), xfer, EET_ExplicitLength, EGL_recalcGL, EPD_noChange, 0, 0, EWM_fileformat);

        if (cond.bad())
        {
            _somiVLOG_ERR("Can't save dicom file: %s, error: %s", dcmFileName.c_str(), cond.text());
            goto failed;
        }
    }
    else
    {
        // image came as file
        if (!somi::fsutil::copyFile(path, dcmFileName, true, true))
        {
            _somiVLOG_ERR("Unable to copy image object from %s to %s", path, dcmFileName.c_str());

            if (!somi::fsutil::pathExists(path))
            {
                _somiVLOG_ERR("%s doesn't exists", path);
            }
            goto failed;
        }
    }

    if (image_dsi == nullptr)
    {
        image_dsi = new somi::dsi::node();
        if (image_dsi == nullptr)
            goto failed;
        free_dsi = true;
    }

    // make index
    if (!image_dsi->createFromDataset(dset).good())
    {
        _somiLOG_ERR("Unable to make DSI from image object");
        goto failed;
    }

    metaInfo = dff->getMetaInfo();
    if (metaInfo)
        image_dsi->addFromDataset(metaInfo);

    image_dsi->add64("cid"sv, session.cid());
    image_dsi->add("caller"sv, session.callingAddress().toString());
    image_dsi->add("callee"sv, session.calledAddress().toString());

    if (!data_params.IsEmpty())
    {
        std::string_view name, value;

        data_params.Start();
        while (data_params.Next(name, value))
        {
            image_dsi->add(name, value);
        }
    }

    // ошибка в анализаторе cppcheck
    // cppcheck-suppress nullPointerRedundantCheck
    if (!image_dsi->write(dsiFileName, true).good())
    {
        _somiVLOG_ERR("Unable to write DSI to %s", dsiFileName.c_str());
        goto failed;
    }

    if (free_dsi)
    {
        if (image_dsi)
        {
            delete image_dsi;
            image_dsi = nullptr;
        }
    }

    if (somi::fsutil::getFileSize(dsiFileName, &dsiFileSize))
    {
        if (index_size)
            *index_size = dsiFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dsiFileName.c_str());
    }

    if (somi::fsutil::getFileSize(dcmFileName, &dcmFileSize))
    {
        if (image_size)
            *image_size = dcmFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dcmFileName.c_str());
    }

    imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        imageList = m_index->setMap("objects"sv, true, 16);
    }
    if (!imageList)
        return false;

    if (dset->findAndGetOFString(DCM_SeriesInstanceUID, serieUID).bad())
    {
        serieUID = "";
    }

    if (dset->findAndGetOFString(DCM_Modality, modality).bad())
    {
        modality = "";
    }

    if (!data_params.IsEmpty())
    {
        t1 = data_params.Findu64("t1"sv);
        t2 = data_params.Findu64("t2"sv);
    }

    {
        somi::dsi::node* imageItem = imageList->setMap(SOPInstanceUID, true, 16, 128, 512);
        imageItem->add("sop"sv, SOPClassUID);
        imageItem->add("ser"sv, serieUID);

        // Use getCurrentXfer because of possible changing TS in onRecieve lua script
        imageItem->add("xfr"s, DcmXfer(dset->getCurrentXfer()).getXferID());
        imageItem->add("mod"sv, modality);
        imageItem->add64("crt"sv, getTimeMilliseconds());
        imageItem->add64("cid"sv, session.cid());

        if (t1)
        {
            uint64_t s1 = data_params.Findu64("s1"sv);

            // store image arrival time - we'll need it for routing
            imageItem->add64("t1"sv, t1);
            imageItem->add64("t2"sv, t2);
            imageItem->add64("t3"sv, timestamp_before_final_image_registration);

            if (s1)
            {
                imageItem->add64("s1"sv, s1);
            }
            else
            {
                imageItem->add64("s1"sv, dcmFileSize);
            }
        }
    }

    if (session.cid())
    {
        somi::dsi::node* cid_paths = m_index->findSubStr("cids"sv);
        if (!cid_paths)
        {
            cid_paths = m_index->setMap("cids"sv, true, 0, 128, 128);
        }
        std::string ocid = std::to_string(session.cid());
        if (cid_paths)
        {
            somi::dsi::node* cid_path = cid_paths->findSubStr(ocid);
            if (!cid_path)
            {
                cid_path = cid_paths->setMap(ocid, true, 0, 64, 128);
                if (cid_path)
                {
                    cid_path->add64("t1"sv, session.startTime());
                    if (t2)
                        cid_path->add64("t2"sv, t2);
                    cid_path->add("caller"sv, session.callingAddress().toString());
                    cid_path->add("callee"sv, session.calledAddress().toString());
                }
            }
            else
            {
                if (t2)
                    cid_path->add64("t2"sv, t2);
            }
        }
    }
    // reset routing status on new image
    //  setRouted(false);

    changeIndex();

    if (data_params.IsEmpty())
    {
        _somiVLOG_INFO("Add new image %s:%s (%" PRIu64 " bytes), study %s",
            SOPClassUID.c_str(),
            SOPInstanceUID.c_str(),
            dcmFileSize,
            getUID().c_str());
    }
    else
    {
        std::string_view caller_sv = data_params.Find("caller", "Unknown_Caller");
        std::string_view callee_sv = data_params.Find("callee", "Unknown_Callee");

        _somiVLOG_INFO("Add new image %s:%s (%" PRIu64 " bytes), study %s (%.*s->%.*s)",
            SOPClassUID.c_str(),
            SOPInstanceUID.c_str(),
            dcmFileSize,
            getUID().c_str(),
            static_cast<int>(caller_sv.length()),
            caller_sv.data(),
            static_cast<int>(callee_sv.length()),
            callee_sv.data());
    }

    m_index->add64("last_added"sv, getTimeMilliseconds());

    // well, now route the image{study}
    //  routeImage(SOPInstanceUID);
    //    routeStudy(true /*force routing - new image! */ );

    m_dicom_size = m_dicom_size + dcmFileSize;

    return true;

failed:
    if (free_dsi && image_dsi)
        delete image_dsi;

    if (dcmFileName.length())
        ::unlink(dcmFileName.c_str());
    if (dsiFileName.length())
        ::unlink(dsiFileName.c_str());

    return false;
}

bool SomiStorageStudyDisk::removeImageFromSent(const std::string& image_uid)
{
    bool changed = false;
    const somi::dsi::node* sent = NULL;

    if (isReadOnly())
        return false;

    sent = m_index->findSubStr("sent"sv);
    if (!sent)
    {
        return true;
    }

    for (unsigned int i = 0; i < sent->get_num_strs(); i++)
    {
        somi::dsi::node* route = itemToNode(sent->get_str(i));
        if (route)
        {
            if (route->remove(image_uid))
                changed = true;
        }
    }
    if (changed)
        changeIndex();

    return true;
}

bool SomiStorageStudyDisk::removeImage(const std::string& SOPInstanceUID, uint64_t* image_size, uint64_t* dsi_size)
{
    uint64_t dcmFileSize = 0, dsiFileSize = 0, fullSize = 0;

    if (!m_index)
        return false;

    if (isReadOnly())
    {
        _somiVLOG_ERR("can't remove image %s from read-only study %s", m_uid.c_str(), SOPInstanceUID.c_str());
        return false;
    }

    somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        imageList = m_index->setMap("objects", true, 16);
    }
    if (!imageList)
        return false;

    if (!imageList->remove(SOPInstanceUID))
        return false;

    std::string dcmFileName
        = somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dcm";
    std::string dsiFileName
        = somi::fsutil::addElementToFilePath(m_metadataPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dsi";

    if (somi::fsutil::getFileSize(dsiFileName, &dsiFileSize))
    {
        fullSize = dsiFileSize;
        if (dsi_size)
            *dsi_size = dsiFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dsiFileName.c_str());
    }

    if (somi::fsutil::getFileSize(dcmFileName, &dcmFileSize))
    {
        fullSize += dcmFileSize;
        if (image_size)
            *image_size = dcmFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dcmFileName.c_str());
    }

    if (::unlink(dcmFileName.c_str()))
    {
        _somiVLOG_ERR("Unable to unlink file %s", dcmFileName.c_str());
    }

    if (::unlink(dsiFileName.c_str()))
    {
        _somiVLOG_ERR("Unable to unlink file %s", dsiFileName.c_str());
    }

    removeImageFromSent(SOPInstanceUID);

    changeIndex();

    if (dcmFileSize >= m_dicom_size)
    {
        m_dicom_size = 0;
    }
    else
    {
        m_dicom_size = m_dicom_size - dcmFileSize;
    }

    _somiVLOG_INFO("Remove image %s, size %" PRIu64 ", full size %" PRIu64 ", study %s",
        SOPInstanceUID.c_str(),
        dcmFileSize,
        fullSize,
        getUID().c_str());

    return true;
}

OFCondition SomiStorageStudyDisk::replaceImage(bool register_duplicate,
    const somi::net::DicomSession& session,
    const std::string& SOPInstanceUID,
    const std::string& fileName,
    DcmFileFormat* dff,
    const somi::list& data_params,
    uint64_t* old_image_size,
    uint64_t* old_dsi_size,
    uint64_t* new_image_size,
    uint64_t* new_dsi_size)
{
    uint64_t dcmFileSize = 0, dsiFileSize = 0, fullSize = 0, prev_dcmFileSize = 0;
    somi::dsi::node oldIndex;

    if (!m_index)
        return EC_IllegalCall;

    if (isReadOnly())
    {
        _somiVLOG_ERR("can't replace image %s in read-only study %s", m_uid.c_str(), SOPInstanceUID.c_str());
        return EC_IllegalCall;
    }

    uint64_t timestamp_before_final_image_registration = getTimeMilliseconds();

    somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        imageList = m_index->setMap("objects"sv, true, 16);
    }
    if (!imageList)
        return EC_IllegalCall;

    DcmFileFormat fileformat;
    if (!dff)
    {
        if (fileName.empty())
            return EC_IllegalParameter;

        OFCondition cond = fileformat.loadFile(fileName.c_str(), EXS_Unknown, EGL_noChange, DCM_MaxReadLength, ERM_autoDetect);
        if (cond.bad())
        {
            _somiVLOG_ERR("%s : reading file: %s", cond.text(), fileName.c_str());
            return cond;
        }
        dff = &fileformat;
    }

    std::string serieUID, SOPClassUID, modality;
    DcmDataset* dset = dff->getDataset();

    if (dset->findAndGetOFString(DCM_SOPClassUID, SOPClassUID).bad() || SOPClassUID.empty())
    {
        _somiLOG_ERR("Wrong SOP Class UID");
        return EC_InvalidValue;
    }
    if (dset->findAndGetOFString(DCM_SeriesInstanceUID, serieUID).bad() || serieUID.empty())
    {
        serieUID = "";
    }
    if (dset->findAndGetOFString(DCM_Modality, modality).bad())
    {
        modality = "";
    }

    std::string dcmFileName
        = somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dcm";
    std::string dsiFileName
        = somi::fsutil::addElementToFilePath(m_metadataPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID)) + ".dsi";

    if (somi::fsutil::getFileSize(dsiFileName, &dsiFileSize))
    {
        fullSize = dsiFileSize;
        if (old_dsi_size)
            *old_dsi_size = dsiFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dsiFileName.c_str());
    }

    if (somi::fsutil::getFileSize(dcmFileName, &prev_dcmFileSize))
    {
        fullSize += prev_dcmFileSize;
        if (old_image_size)
            *old_image_size = prev_dcmFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dcmFileName.c_str());
    }

    oldIndex.read(dsiFileName, true);

    {
        somi::dsi::node* imageItem = imageList->findSubStr(SOPInstanceUID);

        if (!imageItem)
        {
            imageItem = imageList->setMap(SOPInstanceUID, true, 16, 128, 512);
            imageItem->add64("crt"sv, getTimeMilliseconds());
        }
        else
        {
            if (register_duplicate)
            {
                // save previous image params
                somi::dsi::node* duplicates = imageItem->findSubStr("dups"sv);
                if (!duplicates)
                {
                    duplicates = imageItem->setMap("dups"sv, true, 16, 128, 512);
                }

                std::string dup_index = imageItem->findString("crt"sv, "");
                if (dup_index.empty())
                    dup_index = std::to_string(getTimeMilliseconds());

                while (duplicates->findStr(dup_index))
                {
                    dup_index += '-';
                }
                somi::dsi::node* dup = duplicates->setMap(dup_index, true, 16, 128, 512);

                if (dup)
                {
                    uint64_t i = imageItem->findu64("cid"sv);
                    if (i > 0)
                        dup->add64("cid"sv, i);

                    i = imageItem->findu64("crt"sv);
                    if (i > 0)
                        dup->add64("crt"sv, i);

                    i = imageItem->findu64("t1"sv);
                    if (i > 0)
                        dup->add64("t1"sv, i);

                    i = imageItem->findu64("t2"sv);
                    if (i > 0)
                        dup->add64("t2"sv, i);

                    i = imageItem->findu64("t3"sv);
                    if (i > 0)
                        dup->add64("t3"sv, i);

                    i = imageItem->findu64("s1"sv);
                    if (i > 0)
                        dup->add64("s1"sv, i);

                    std::string s = imageItem->findString("ser"sv);
                    if (!s.empty())
                        dup->add("ser"sv, s);

                    s = imageItem->findString("mod"sv);
                    if (!s.empty())
                        dup->add("mod"sv, s);

                    s = imageItem->findString("xfr"sv);
                    if (!s.empty())
                        dup->add("xfr"sv, s);

                    s = imageItem->findString("sop"sv);
                    if (!s.empty())
                        dup->add("sop"sv, s);
                }
                else
                {
                    _somiVLOG_ERR(
                        "Failed to create DSI object for duplicate: %s, %s", SOPInstanceUID.c_str(), dup_index.c_str());
                }
            }
        }

        imageItem->add("sop"sv, SOPClassUID);
        imageItem->add("ser"sv, serieUID);
        // Use getCurrentXfer because of possible changing TS in onRecieve lua script
        imageItem->add("xfr"s, DcmXfer(dset->getCurrentXfer()).getXferID());
        imageItem->add("mod"sv, modality);
        imageItem->add64("crt"sv, getTimeMilliseconds());
        if (session.cid())
        {
            // set new cid from the last session
            imageItem->add64("cid"sv, session.cid());
        }
        else
        {
            if (register_duplicate)
            {
                _somiVLOG_WARN("Empty CID for %s", SOPInstanceUID.c_str());
                imageItem->add64("cid"sv, uint64_t{ 0 });
            }
            else
            {
                // suppose that we should keep previous cid if caller does not ask to register duplicate
                // ... nothing to do previous cid is already there
            }
        }
    }

    if (!fileName.length() || !somi::fsutil::pathExists(fileName))
    {
        // determine the transfer syntax which shall be used to write the information to the file
        E_TransferSyntax xfer = dset->getOriginalXfer();

        // image came as memory dataset
        // we have to store meta header here !!!
        OFCondition cond
            = dff->saveFile(dcmFileName.c_str(), xfer, EET_ExplicitLength, EGL_recalcGL, EPD_noChange, 0, 0, EWM_fileformat);

        if (cond.bad())
        {
            _somiVLOG_ERR("Can't save dicom file: %s, error: %s", dcmFileName.c_str(), cond.text());
            return cond;
        }
    }
    else if (!somi::fsutil::copyFile(fileName, dcmFileName, true, true))
    {
        _somiVLOG_ERR("Failed to replace dicom object %s->%s", fileName.c_str(), dcmFileName.c_str());
        return EC_InternalError;
    }

    if (!data_params.IsEmpty())
    {
        std::string_view name, value;

        data_params.Start();
        while (data_params.Next(name, value))
        {
            oldIndex.add(name, value);
        }
    }

    oldIndex.updateFromDataset(dff->getDataset());

    DcmItem* metaInfo = dff->getMetaInfo();
    if (metaInfo)
        oldIndex.addFromDataset(metaInfo);

    if (!oldIndex.write(dsiFileName, true, true).good())
    {
        _somiVLOG_ERR("Failed to update index file %s", dsiFileName.c_str());
    }

    if (somi::fsutil::getFileSize(dsiFileName, &dsiFileSize))
    {
        fullSize = dsiFileSize;
        if (new_dsi_size)
            *new_dsi_size = dsiFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dsiFileName.c_str());
    }

    if (somi::fsutil::getFileSize(dcmFileName, &dcmFileSize))
    {
        fullSize += dcmFileSize;
        if (new_image_size)
            *new_image_size = dcmFileSize;
    }
    else
    {
        _somiVLOG_ERR("Unable to get file size %s", dcmFileName.c_str());
    }

    uint64_t t1 = 0, t2 = 0;
    if (!data_params.IsEmpty())
    {
        t1 = data_params.Findu64("t1"sv);
        t2 = data_params.Findu64("t2"sv);
    }

    somi::dsi::node* imageItem = imageList->findSubStr(SOPInstanceUID);
    if (imageItem)
    {
        if (t1)
        {
            imageItem->add64("t1"sv, t1);
            imageItem->add64("t2"sv, t2);
            imageItem->add64("t3"sv, timestamp_before_final_image_registration);
            if (imageItem->findu64("s1"sv) == 0)
            {
                imageItem->add64("s1"sv, dcmFileSize);
            }
        }
    }

    if (session.cid())
    {
        somi::dsi::node* cid_paths = m_index->findSubStr("cids"sv);
        if (!cid_paths)
        {
            cid_paths = m_index->setMap("cids"sv, true, 0, 128, 128);
        }
        std::string ocid = u64to_ostr(session.cid());
        if (cid_paths)
        {
            somi::dsi::node* cid_path = cid_paths->findSubStr(ocid);
            if (!cid_path)
            {
                cid_path = cid_paths->setMap(ocid, true, 0, 64, 128);
                if (cid_path)
                {
                    cid_path->add64("t1"sv, session.startTime());
                    if (t2)
                        cid_path->add64("t2"sv, t2);
                    cid_path->add("caller"sv, session.callingAddress().toString());
                    cid_path->add("callee"sv, session.calledAddress().toString());
                }
            }
            else
            {
                if (t2)
                    cid_path->add64("t2"sv, t2);
            }
        }
    }

    changeIndex();

    if (m_dicom_size <= prev_dcmFileSize)
    {
        m_dicom_size = 0;
    }
    else
    {
        m_dicom_size = m_dicom_size - prev_dcmFileSize;
    }

    m_dicom_size = m_dicom_size + dcmFileSize;

    _somiVLOG_INFO("Replaced image %s, prev size %" PRIu64 ", new size %" PRIu64 ", full size %" PRIu64 ", study %s",
        SOPInstanceUID.c_str(),
        prev_dcmFileSize,
        dcmFileSize,
        fullSize,
        getUID().c_str());

    return EC_Normal;
}

bool SomiStorageStudyDisk::getListOfModalities(std::set<std::string>& list) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        std::string modality = m_index->findString(0x00080060);

        if (modality.length() == 0)
            return false;

        list.emplace(std::move(modality));

        return true;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        // std::string imageUid = imageList->get_sstr_name(p);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::string seriesUID = image->findString("ser"sv);

            if (list.find(seriesUID) == list.end())
            {
                std::string modality = image->findString("mod"sv);

                if (modality.length())
                    list.emplace(std::move(modality));
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::getSeriesData(
    const std::function<void(const std::string& seriesUID, const somi::dsi::node& data)>& reader, bool toUTF8) const
{
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    std::set<std::string> series;

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::string seriesUID = image->findString("ser"sv);

            if (series.find(seriesUID) == series.end())
            {
                std::string imageUid{ imageList->get_str_name(p) };
                std::unique_ptr<SomiStorageImage> imu = allocImage(true, imageUid, toUTF8);
                if (imu)
                {
                    auto seriesDSI = imu->getDSI();
                    if (seriesDSI)
                    {
                        reader(seriesUID, *seriesDSI);
                    }
                }
                series.emplace(std::move(seriesUID));
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::getListOfModalitiesSeries(std::map<std::string, std::vector<std::string>>& list) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        std::string modality = m_index->findString(0x00080060);

        if (modality.length() == 0)
            return false;

        list.emplace(std::move(modality), std::vector<std::string>{});

        return true;
    }

    std::map<std::string, std::string> series;

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::string seriesUID = image->findString("ser"sv);

            if (series.find(seriesUID) == series.end())
            {
                std::string modality = image->findString("mod"sv);

                if (modality.length() == 0)
                {
                    std::unique_ptr<SomiStorageImage> imu;

                    std::string imageUid{ imageList->get_str_name(p) };
                    imu = allocImage(true, imageUid, false);

                    if (imu && imu->getDSI())
                    {
                        modality = imu->getDSI()->findString(0x00080060);
                    }
                }

                if (modality.length())
                    series.emplace(std::move(seriesUID), std::move(modality));
            }
        }
    }

    // std::string seriesUID, modality;
    for (auto& serie : series)
    {
        auto it = list.find(serie.second);
        if (it == list.end())
        {
            list.emplace(std::move(serie.second), std::vector<std::string>{ std::move(serie.first) });
        }
        else
        {
            it->second.emplace_back(std::move(serie.first));
        }
    }

    return true;
}

unsigned long SomiStorageStudyDisk::getNumImages() const
{
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        return 0;
    }

    return imageList->get_num_strs();
}

bool SomiStorageStudyDisk::getListOfImages(std::vector<somi::storage::ObjectInfo>& list) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    list.reserve(imageList->get_num_strs());

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* imageItemStr = imageList->get_str(i);
        std::string imageUid{ imageList->get_str_name(imageItemStr) };

        if (imageUid.length())
        {
            std::string pathToDcm = pathObject(imageUid);
            std::string sop, xfr;
            if (hasContainer(imageItemStr))
            {
                sop = itemToNode(imageItemStr)->findString("sop"sv);
                xfr = itemToNode(imageItemStr)->findString("xfr"sv);
            }

            list.push_back({ .uid = imageUid, .sop = sop, .xfr = xfr, .path = pathToDcm });
        }
    }
    return true;
}

bool SomiStorageStudyDisk::getListOfImages(somi::dsi::node& list, bool onetoone) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* imageItemStr = imageList->get_str(i);
        auto imageUid = imageList->get_str_name(imageItemStr);

        if (imageUid.length())
        {
            std::string pathToDcm
                = somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(imageUid)) + ".dcm";

            somi::dsi::node* image;
            if (onetoone)
            {
                image = list.setMap(imageUid, true, 16, 64, 256);
            }
            else
            {
                image = list.findSubStr(imageUid);
                if (!image)
                    image = list.setMap(imageUid, true, 16, 64, 256);
            }

            image->add("path"sv, pathToDcm);

            if (hasContainer(imageItemStr))
            {
                image->add("sop"sv, itemToNode(imageItemStr)->findString("sop"sv));
                image->add("xfr"sv, itemToNode(imageItemStr)->findString("xfr"sv));
            }
        }
    }
    return true;
}

bool SomiStorageStudyDisk::getListOfSeries(std::set<std::string>& series) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        // std::string imageUid = imageList->get_sstr_name(p);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::string seriesUID = image->findString("ser"sv);

            if (series.find(seriesUID) == series.end())
            {
                series.emplace(std::move(seriesUID));
            }
        }
    }
    return true;
}

unsigned int SomiStorageStudyDisk::getNumberOfSeries() const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return 0;
    }

    std::set<std::string> series;

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        // std::string imageUid = imageList->get_sstr_name(p);
        const somi::dsi::node* image = itemToNode(p);

        if (image)
        {
            std::string seriesUID = image->findString("ser"sv);

            if (series.find(seriesUID) == series.end())
                series.emplace(std::move(seriesUID));
        }
    }

    return static_cast<unsigned int>(series.size());
}

unsigned int SomiStorageStudyDisk::getNumberOfSeriesInstances(const std::string& series_uid) const
{
    unsigned int num = 0;

    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return num;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        const somi::dsi::node* image = itemToNode(p);

        if (image && image->matches(true, "ser"s, series_uid))
            num++;
    }
    return num;
}

bool SomiStorageStudyDisk::getListOfSeriesImages(
    const std::string& seriesUID, std::vector<somi::storage::ObjectInfo>& list) const
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* p = imageList->get_str(i);
        const somi::dsi::node* image = itemToNode(p);

        if (image && image->matches(true, "ser"s, seriesUID))
        {
            std::string imageUid{ imageList->get_str_name(p) };
            if (imageUid.length())
            {
                std::string pathToDcm = pathObject(imageUid);
                std::string sop, xfr;
                if (hasContainer(p))
                {
                    sop = itemToNode(p)->findString("sop"sv);
                    xfr = itemToNode(p)->findString("xfr"sv);
                }

                list.push_back({ .uid = imageUid, .sop = sop, .xfr = xfr, .path = pathToDcm });
            }
        }
    }
    return true;
}

bool SomiStorageStudyDisk::checkImageSent(const std::string& dest_guid, const std::string& image_uid) const
{
    std::string dateSent;
    const somi::dsi::node *sent = NULL, *images = NULL;

    sent = m_index->findSubStr("sent"sv);
    if (!sent)
    {
        return false;
    }

    images = sent->findSubStr(dest_guid);
    if (!images)
        return false;

    if (!images->find(image_uid, dateSent))
        return false;

    return true;
}

bool SomiStorageStudyDisk::markImageSent(const somi::net::DicomSession& session,
    const std::string& dest_guid,
    const std::string& image_uid,
    bool sent_okay,
    uint64_t start_time_ms,
    uint64_t end_time_ms,
    uint64_t size,
    const std::string& log_uid,
    const char* status)
{
    somi::dsi::node* route_paths;

    if (isReadOnly())
        return false;

    route_paths = m_index->findSubStr("route_paths"sv);
    if (route_paths)
    {
        route_paths = route_paths->findSubStr(dest_guid);
    }
    if (!route_paths)
    {
        // checking for manual send paths
        route_paths = m_index->findSubStr("send_paths"sv);
        if (!route_paths)
        {
            _somiVLOG_WARN("Unable to find log entry for '%s'->'%s'", dest_guid.c_str(), image_uid.c_str());
            return false;
        }
        route_paths = route_paths->findSubStr(dest_guid);
        if (!route_paths)
        {
            _somiVLOG_WARN("Unable to find log entry for '%s'->'%s'", dest_guid.c_str(), image_uid.c_str());
            return false;
        }
        if (!log_uid.length())
            return false;

        route_paths = route_paths->findSubStr(log_uid);
        if (!route_paths)
        {
            _somiVLOG_WARN(
                "Unable to find log entry for '%s'->'%s'->'%s'", dest_guid.c_str(), image_uid.c_str(), log_uid.c_str());
            return false;
        }
    }

    if (!route_paths->findStr("cid"sv))
    {
        route_paths->add64("cid"sv, session.cid());
        route_paths->add("caller"sv, session.callingAddress().toString());
    }

    somi::dsi::node* cid_paths = route_paths->findSubStr("cids"sv);
    if (!cid_paths)
    {
        cid_paths = route_paths->setMap("cids"sv, true, 0, 32, 32);
    }

    std::string ocid = u64to_ostr(session.cid());
    if (cid_paths)
    {
        somi::dsi::node* cid_path = cid_paths->findSubStr(ocid);
        if (!cid_path)
        {
            cid_path = cid_paths->setMap(ocid, true, 0, 64, 128);
            if (cid_path)
            {
                cid_path->add64("t1"sv, session.startTime());
                if (end_time_ms)
                {
                    cid_path->add64("t2"sv, end_time_ms);
                }
                cid_path->add("callee"sv, session.calledAddress().toString());
            }
        }
        else
        {
            if (end_time_ms)
            {
                cid_path->add64("t2"sv, end_time_ms);
            }
        }
    }

    {
        somi::dsi::node* route_time_stats = route_paths->setMap(image_uid, true, 16, 128, 512);
        if (route_time_stats)
        {
            route_time_stats->add64("t1"sv, start_time_ms);
            route_time_stats->add64("t2"sv, end_time_ms);
            route_time_stats->add64("s1"sv, size);
            if (sent_okay)
            {
                if (status)
                {
                    route_time_stats->add("s"sv, status);
                }
            }
            else
            {
                route_time_stats->add("s"sv, status ? status : "failed");
            }
            route_time_stats->add64("c"sv, session.cid());
        }
        route_paths->add64("last_t2"sv, end_time_ms);
    }

    changeIndex();

    return true;
}

bool SomiStorageStudyDisk::updateSendPath(
    const somi::net::DicomSession& session, const std::string& dest_guid, const std::string& log_uid)
{
    somi::dsi::node* route_paths;
    bool updateIsRequired = false;

    // ищем ветку в автоматических маршрутах
    route_paths = m_index->findSubStr("route_paths"sv);
    if (route_paths)
    {
        route_paths = route_paths->findSubStr(dest_guid);
    }
    // если не найдено ищем в ветках ручной отправки
    if (!route_paths)
    {
        // checking for manual send paths
        route_paths = m_index->findSubStr("send_paths"sv);
        if (!route_paths)
        {
            _somiVLOG_WARN("Unable to find log entry for '%s'", dest_guid.c_str());
            return false;
        }
        route_paths = route_paths->findSubStr(dest_guid);
        if (!route_paths)
        {
            _somiVLOG_WARN("Unable to find log entry for '%s'", dest_guid.c_str());
            return false;
        }
        if (!log_uid.length())
            return false;

        route_paths = route_paths->findSubStr(log_uid);
        if (!route_paths)
        {
            _somiVLOG_WARN("Unable to find log entry for '%s'->'%s'", dest_guid.c_str(), log_uid.c_str());
            return false;
        }
    }

    // известна ли информация об адресе отправителя
    // от имени которого осуществляется посылка данных ?
    if (!route_paths->findStr("caller"sv))
    {
        // нет, нужно обновить
        updateIsRequired = true;
    }

    if (isReadOnly())
        // в данный момент обновление невозможно, просто сообщаем статус необходимости
        return updateIsRequired;

    if (updateIsRequired)
    {
        // заполняем поле адреса отправителя
        route_paths->add("caller"sv, session.callingAddress().toString());
        changeIndex();
    }

    return true;
}

unsigned int SomiStorageStudyDisk::calculateCommitStatus() const
{
    const somi::dsi::node* path = m_index->findSubStr("route_paths"sv);

    if (!path)
        return 0;

    int num_failed = 0, num_ok = 0, num_part = 0;

    for (unsigned int i = 0; i < path->get_num_strs(); i++)
    {
        somi::dsi::str_item* route_item = path->get_str(i);
        const somi::dsi::node* routeItem = itemToNode(route_item);

        if (routeItem)
        {
            switch (routeItem->findi("commit_status"sv, 0))
            {
                case 0:
                case 1:
                    break;
                case 2:
                    num_ok++;
                    break;
                case 3:
                    num_part++;
                    break;
                case 4:
                    num_failed++;
                    break;
            }
        }
    }

    path = m_index->findSubStr("send_paths"sv);

    if (path)
    {
        for (unsigned int i = 0; i < path->get_num_strs(); i++)
        {
            somi::dsi::str_item* send_item = path->get_str(i);
            const somi::dsi::node* sendItem = itemToNode(send_item);

            if (sendItem)
            {
                for (unsigned int j = 0; j < sendItem->get_num_strs(); j++)
                {
                    somi::dsi::str_item* log_item = sendItem->get_str(j);
                    const somi::dsi::node* logItem = itemToNode(log_item);

                    if (logItem)
                    {
                        switch (logItem->findi("commit_status"sv, 0))
                        {
                            case 0:
                            case 1:
                                break;
                            case 2:
                                num_ok++;
                                break;
                            case 3:
                                num_part++;
                                break;
                            case 4:
                                num_failed++;
                                break;
                        }
                    }
                }
            }
        }
    }

    if (num_failed)
    {
        if (num_part || num_ok)
            return 3;

        return 4;
    }

    if (num_part)
        return 3;

    if (num_ok)
        return 2;

    return 0;
}

unsigned int SomiStorageStudyDisk::calculateTransferStatus() const
{
    int num_complete_paths = 0;
    int num_failed_paths = 0;
    int num_partial_paths = 0;
    int num_inprog_paths = 0;

    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        // no list of images ?
        return 0;
    }

    const somi::dsi::node* route_paths = m_index->findSubStr("route_paths"sv);

    if (route_paths)
    {
        for (unsigned int j = 0; j < route_paths->get_num_strs(); j++)
        {
            somi::dsi::str_item* item = route_paths->get_str(j);
            somi::dsi::node* path = itemToNode(item);
            int num_notrouted_images = 0, num_routed_images = 0, num_failed_images = 0;
            std::string reason;

            somi::list subjects;
            std::string subject;
            if (path)
            {
                auto route_uid = route_paths->get_str_name(item);
                if (route_uid.starts_with("log "sv))
                    continue;

                // get list of failed images
                subject = path->findString("subject"sv, "study");
                reason = path->findString("reason"sv, "");

                const somi::dsi::node* rsubjs = path->findSubStr("subjects"sv);
                if (rsubjs)
                {
                    for (unsigned int i = 0; i < rsubjs->get_num_strs(); i++)
                    {
                        auto subjUid = rsubjs->get_str_name(rsubjs->get_str(i));
                        subjects.Add(subjUid, "1", true);
                    }
                }
            }
            if ((subject.length() == 0 || subject == "study") && subjects.IsEmpty())
            {
                // fallback and compatibility with previous versions
                subject = "study";
                subjects.Add(getUID(), "1");
            }
            for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
            {
                auto imageUid = imageList->get_str_name(imageList->get_str(i));

                // load image info
                std::string /*sopClassUID,*/ seriesUID;

                // new format
                somi::dsi::str_item* imageItemStr = imageList->get_str(i);

                if (hasContainer(imageItemStr))
                {
                    // sopClassUID = itemToNode(imageItemStr)->findString("sop"sv, "");
                    seriesUID = itemToNode(imageItemStr)->findString("ser"sv, "");
                }

                bool bMatchesSubject = false;

                if (subject == "study")
                {
                    bMatchesSubject = true;
                }
                else if (subject == "series")
                {
                    if (!subjects.Find(seriesUID).empty())
                        bMatchesSubject = true;
                }
                else if (subject == "image")
                {
                    if (!subjects.Find(imageUid).empty())
                        bMatchesSubject = true;
                }

                if (bMatchesSubject)
                {
                    if (path)
                    {
                        std::string rimage_params = path->findString(imageUid, "");
                        if (!rimage_params.length())
                        {
                            num_notrouted_images++;
                            continue;
                        }

                        uint64_t rimage_time = 0;

                        if (strchr(rimage_params.c_str(), '|'))
                        {
                            somi::list rparams;
                            rparams.Parse(rimage_params);

                            rimage_time = rparams.Findu64("t2"sv, 0);
                            auto image_route_status = rparams.Find("s"sv, "");

                            if (image_route_status.length() && image_route_status != "ok")
                            {
                                if (image_route_status == "skip")
                                {
                                    num_routed_images++;
                                    continue;
                                }
                                else
                                {
                                    num_failed_images++;
                                    continue;
                                }
                            }

                            if (rimage_time == 0)
                            {
                                num_notrouted_images++;
                                continue;
                            }
                        }
                        else
                        {
                            rimage_time = ostr2uint64(rimage_params);
                        }

                        if (rimage_time > 0)
                        {
                            num_routed_images++;
                        }
                        else
                        {
                            num_failed_images++;
                        }
                    }
                    else
                    {
                        num_notrouted_images++;
                    }
                }
            }

            int status = 0;

            if (num_routed_images)
            {
                // partial or complete
                if (!num_failed_images && !num_notrouted_images)
                {
                    // complete
                    status = 2;
                }
                else
                    // partial
                    status = 3;
            }
            else
            {
                // failed or complete (if no images to route)
                if (num_failed_images)
                {
                    // failed
                    status = 4;
                }
                else
                {
                    if (num_notrouted_images)
                    {
                        // failed or in progress
                        if (reason.length() && reason != "ok")
                        {
                            // possible failed
                            status = 4;
                        }
                        else
                            // still in progress
                            status = 1;
                    }
                    else
                        // mark as complete for now
                        status = 2;
                }
            }

            switch (status)
            {
                case 1:
                    num_inprog_paths++;
                    break;
                case 2:
                    num_complete_paths++;
                    break;
                case 3:
                    num_partial_paths++;
                    break;
                case 4:
                    num_failed_paths++;
                    break;
            }
        }
    }

    //    _somiVLOG_DEBUG("inprog=%d, complete=%d, partial=%d, failed=%d", num_inprog_paths, num_complete_paths,
    //    num_partial_paths, num_failed_paths);

    if (num_failed_paths && !num_complete_paths && !num_partial_paths)
        return 4;

    if (num_partial_paths || num_failed_paths)
        return 3;

    if (num_complete_paths)
        return 2;

    if (num_inprog_paths)
        return 1;

    return 0;
}

static bool ImageRouteParamsComp(const deImageRouteParams& a, const deImageRouteParams& b)
{
    return a.priority < b.priority;
}

// return list of not routed images with sop class and transfer syntax info
bool SomiStorageStudyDisk::getRoutePathImages(
    bool onlyNotRouted, const std::string& routeUid, std::list<deImageRouteParams>& list, bool& hasImages)
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    const somi::dsi::node *route_paths = NULL, *path = NULL;
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    somi::list subjects;
    std::string subject;

    route_paths = m_index->findSubStr("route_paths"sv);
    if (route_paths)
    {
        path = route_paths->findSubStr(routeUid);

        if (path)
        {
            subject = path->findString("subject"sv, "study");

            const somi::dsi::node* rsubjs = path->findSubStr("subjects"sv);
            if (rsubjs)
            {
                for (unsigned int i = 0; i < rsubjs->get_num_strs(); i++)
                {
                    auto subjUid = rsubjs->get_str_name(rsubjs->get_str(i));

                    subjects.Add(subjUid, "1", true);
                    //                    _somiVLOG_DEBUG("subject uid = %s", subjUid);
                }
            }
        }
    }

    if ((subject.length() == 0 || subject == "study") && subjects.IsEmpty())
    {
        // fallback and compatibility with previous versions
        subject = "study";
        subjects.Add(getUID(), "1");
    }

    hasImages = false;

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        auto imageUid = imageList->get_str_name(imageList->get_str(i));

        // load image info
        uint64_t imagePriority = 100;
        std::string sopClassUID, seriesUID, xfr;

        // new format
        somi::dsi::str_item* imageItemStr = imageList->get_str(i);

        if (hasContainer(imageItemStr))
        {
            sopClassUID = itemToNode(imageItemStr)->findString("sop"sv);
            seriesUID = itemToNode(imageItemStr)->findString("serie"sv);
            xfr = itemToNode(imageItemStr)->findString("xfr"sv);
            uint64_t t1 = itemToNode(imageItemStr)->findu64("t1"sv, 0);

            imagePriority = t1;
        }

        bool bMatchesSubject = false;

        //        _somiVLOG_DEBUG("subject '%s' study '%s' series '%s' image '%s'", subject.c_str(), getUID().c_str(),
        //        seriesUID.c_str(), imageUid);

        if (subject == "study")
        {
            bMatchesSubject = true;
        }
        else if (subject == "series")
        {
            if (!subjects.Find(seriesUID).empty())
                bMatchesSubject = true;
        }
        else if (subject == "image")
        {
            if (!subjects.Find(imageUid).empty())
                bMatchesSubject = true;
        }

        if (bMatchesSubject)
        {
            if (path)
            {
                if (!onlyNotRouted || !path->findStr(imageUid))
                {
                    list.emplace_back(std::string{ imageUid }, sopClassUID, xfr, imagePriority);
                }
            }
            else
            {
                list.emplace_back(std::string{ imageUid }, sopClassUID, xfr, imagePriority);
            }
        }
    }

    // sort list of images, by default we use image arrival time
    list.sort(ImageRouteParamsComp);

    // find first instance of "image" type, move it to top
    auto it = list.begin();
    for (; it != list.end() && somi::dicom::Utils::sopClassToRecordType((*it).SOPClassUID) != somi::dicom::Utils::ORT_Image;
         it++)
        ;
    if (it != list.end())
    {
        // we have at least one "real radiology image"
        if (it != list.begin())
        {
            // move first "real radiology image" to top of the list
            list.splice(list.begin(), list, it);
        }
        // has at least one "image"
        hasImages = true;
    }

    return true;
}

bool SomiStorageStudyDisk::getSendStatus(const somi::net::Address& calledAddress, std::string& sStatus)
{
    const somi::dsi::node* path = nullptr;
    bool bRet = false;

    // start from root item
    path = m_index->findSubStr("send_paths"sv);
    if (!path)
    {
        return bRet;
    }

    // ignore remoteUIDs and analyze all records
    for (unsigned int i = 0; i < path->get_num_strs(); i++)
    {
        somi::dsi::str_item* send_item = path->get_str(i);
        const somi::dsi::node* item = itemToNode(send_item);

        if (send_item && item)
        {
            std::string addr, status;

            item->find("called"sv, addr);
            item->find("reason", status, "");

            if (calledAddress.matches(somi::net::Address(addr)))
            {
                bRet = true;
                sStatus = status;

                break;
            }
        }
    }
    return bRet;
}

bool SomiStorageStudyDisk::getSendPathImages(bool onlyNotSent,
    const std::string& remoteUid,
    const std::string& logUid,
    std::list<deImageRouteParams>& list,
    bool& hasImages)
{
    // iterate through list of images
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    const somi::dsi::node* path = NULL;
    if (!imageList)
    {
        // no list of images ?
        return false;
    }

    path = m_index->findSubStr("send_paths"sv);
    if (!path)
        return false;

    path = path->findSubStr(remoteUid);
    if (!path)
        return false;

    path = path->findSubStr(logUid);
    if (!path)
        return false;

    hasImages = false;

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        auto imageUid = imageList->get_str_name(imageList->get_str(i));

        uint64_t imagePriority = 100;
        std::string sopClassUID, xfr;

        somi::dsi::str_item* imageItemStr = imageList->get_str(i);

        if (hasContainer(imageItemStr))
        {
            // new style image info
            sopClassUID = itemToNode(imageItemStr)->findString("sop"sv);
            xfr = itemToNode(imageItemStr)->findString("xfr"sv);
            uint64_t t1 = itemToNode(imageItemStr)->findu64("t1"sv, 0);

            imagePriority = t1;
        }

        if (!onlyNotSent || !path->findStr(imageUid))
        {
            list.emplace_back(std::string{ imageUid }, sopClassUID, xfr, imagePriority);
        }
    }

    // sort list of images, by default we use image arrival time
    list.sort(ImageRouteParamsComp);

    // find first instance of "image" type, move it to top
    auto it = list.begin();
    for (; it != list.end() && somi::dicom::Utils::sopClassToRecordType((*it).SOPClassUID) != somi::dicom::Utils::ORT_Image;
         it++)
        ;
    if (it != list.end())
    {
        // we have at least one "real radiology image"
        if (it != list.begin())
        {
            // move first "real radiology image" to top of the list
            list.splice(list.begin(), list, it);
        }
        // has at least one "image"
        hasImages = true;
    }

    return true;
}

bool SomiStorageStudyDisk::getListOfNotCommitedImages(
    const std::string& remoteUid, const std::string& logUid, std::list<deImageRouteParams>& list) const
{
    const somi::dsi::node* path = NULL;

    if (logUid.length())
    {
        path = m_index->findSubStr("send_paths"sv);
        if (!path)
            return false;

        path = path->findSubStr(remoteUid);
        if (!path)
            return false;

        path = path->findSubStr(logUid);
        if (!path)
            return false;
    }
    else
    {
        path = m_index->findSubStr("route_paths"sv);
        if (!path)
            return false;
        path = path->findSubStr(remoteUid);
        if (!path)
            return false;
    }

    if (!path)
        return false;

    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
        return false;

    for (unsigned int i = 0; i < path->get_num_strs(); i++)
    {
        somi::dsi::str_item* item = path->get_str(i);
        const somi::dsi::node* subitem = itemToNode(item);

        if (subitem)
        {
            uint64_t t1 = subitem->findu64("t1"sv);
            if (t1)
            {
                std::string send_status = subitem->findString("s"sv);
                if (send_status == "ok"sv || send_status == "0"sv)
                {
                    std::string commit_status = subitem->findString("cs"sv);
                    if (commit_status != "0"sv)
                    {
                        auto image_uid = path->get_str_name(item);
                        somi::dsi::str_item* object = imageList->findStr(image_uid);
                        if (object)
                        {
                            std::string sopClassUID, xfr;
                            if (hasContainer(object))
                            {
                                if (!itemToNode(object)->find("sop"sv, sopClassUID) || !itemToNode(object)->find("xfr"sv, xfr))
                                {
                                    _somiVLOG_ERR("Failed to load IOD params! %.*s",
                                        static_cast<int>(image_uid.size()),
                                        image_uid.data());
                                    continue;
                                }
                            }
                            list.emplace_back(std::string{ image_uid }, sopClassUID, xfr, 0);
                        }
                    }
                }
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::commitStart(
    const std::string& transactionUid, const std::string& dest_guid, const std::string& log_uid)
{
    somi::dsi::node* path = NULL;

    if (isReadOnly())
    {
        _somiLOG_ERR("Can't log commit transaction in read-only mode");
        return false;
    }

    if (log_uid.length())
    {
        path = m_index->findSubStr("send_paths"sv);
        if (!path)
            return false;

        path = path->findSubStr(dest_guid);
        if (!path)
            return false;

        path = path->findSubStr(log_uid);
        if (!path)
            return false;
    }
    else
    {
        path = m_index->findSubStr("route_paths"sv);
        if (!path)
            return false;
        path = path->findSubStr(dest_guid);
        if (!path)
            return false;
    }

    if (!path)
        return false;

    somi::dsi::node* tpath = path->findSubStr("commits"sv);
    if (!tpath)
    {
        tpath = path->setMap("commits"sv);
    }

    if (!tpath)
    {
        _somiVLOG_ERR("Failed to register commitment transaction %s in study index", transactionUid.c_str());
        return false;
    }

    somi::dsi::node* trans_item = tpath->findSubStr(transactionUid);
    if (!trans_item)
    {
        trans_item = tpath->setMap(transactionUid);
    }

    if (!trans_item)
    {
        _somiVLOG_ERR("Failed to register commitment transaction %s in study index", transactionUid.c_str());
        return false;
    }

    if (trans_item->add64("t1"sv, getTimeMilliseconds()))
    {
        _somiVLOG_INFO("Begin commitment transaction %s:%s:%s->%s:%s",
            transactionUid.c_str(),
            getStorageName().c_str(),
            getUID().c_str(),
            dest_guid.c_str(),
            log_uid.c_str());

        m_index->add64("commitreq"sv, getTimeMilliseconds());

        changeIndex();

        return true;
    }

    return false;
}

bool SomiStorageStudyDisk::commitFinish(const std::string& transactionUid, Uint16 status)
{
    if (isReadOnly())
    {
        _somiLOG_ERR("Can't finish commit transaction in read-only mode");
        return false;
    }

    // find transaction
    // first iterate over route paths
    const somi::dsi::node* path = m_index->findSubStr("route_paths"sv);

    if (!path)
        return false;

    somi::dsi::node *commitItem = NULL, *pathRoot = NULL;
    std::string pathUid, logUid;

    for (unsigned int i = 0; i < path->get_num_strs(); i++)
    {
        somi::dsi::str_item* route_item = path->get_str(i);
        somi::dsi::node* routeItem = itemToNode(route_item);

        if (routeItem)
        {
            const somi::dsi::node* commits = routeItem->findSubStr("commits"sv);

            if (commits)
            {
                commitItem = commits->findSubStr(transactionUid);
                if (commitItem)
                {
                    pathUid = path->get_str_name(route_item);
                    pathRoot = routeItem;
                    break;
                }
            }
        }
    }

    // did we find it ?
    if (!commitItem)
    {
        // okay, lets check manual sent paths
        path = m_index->findSubStr("send_paths"sv);

        if (!path)
            return false;

        for (unsigned int i = 0; (commitItem == NULL) && (i < path->get_num_strs()); i++)
        {
            somi::dsi::str_item* send_item = path->get_str(i);
            const somi::dsi::node* sendItem = itemToNode(send_item);

            if (sendItem)
            {
                for (unsigned int j = 0; j < sendItem->get_num_strs(); j++)
                {
                    somi::dsi::str_item* log_item = sendItem->get_str(j);
                    somi::dsi::node* logItem = itemToNode(log_item);

                    if (logItem)
                    {
                        const somi::dsi::node* commits = logItem->findSubStr("commits"sv);

                        if (commits)
                        {
                            commitItem = commits->findSubStr(transactionUid);
                            if (commitItem)
                            {
                                pathUid = path->get_str_name(send_item);
                                logUid = sendItem->get_str_name(log_item);
                                pathRoot = logItem;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    if (commitItem)
    {
        _somiVLOG_INFO(
            "End commitment transaction %s:%s:%s", transactionUid.c_str(), getStorageName().c_str(), getUID().c_str());

        std::list<deImageRouteParams> imageList;
        bool hasImages = false;

        // calculate commit status
        if (logUid.length())
        {
            // manual send
            if (!getSendPathImages(false, pathUid, logUid, imageList, hasImages)) {}
        }
        else
        {
            // auto routing
            if (!getRoutePathImages(false, pathUid, imageList, hasImages)) {}
        }

        int num_of_succ_commited = 0, num_of_not_commited = 0, num_of_fail_commited = 0;

        auto vfirst = imageList.begin();
        auto vend = imageList.end();

        while (vfirst != vend)
        {
            const somi::dsi::node* image = pathRoot->findSubStr((*vfirst).InstanceUID);
            if (image)
            {
                uint64_t c = image->findu64("ct"sv);
                std::string cs = image->findString("cs"sv);

                if (c && cs.length())
                {
                    if (cs != "0"sv)
                    {
                        // something bad with commitment status, failed!
                        num_of_fail_commited++;
                    }
                    else
                    {
                        // good ! status == 0
                        num_of_succ_commited++;
                    }
                }
                else
                {
                    num_of_not_commited++;
                }
            }
            else
            {
                // image not sent!
                num_of_not_commited++;
            }
            vfirst++;
        }

        unsigned int commit_status = 0;

        if (num_of_fail_commited)
        {
            if (num_of_succ_commited)
            {
                // partially
                commit_status = 3;
            }
            else
            {
                // failed!
                commit_status = 4;
            }
        }
        else if (num_of_not_commited)
        {
            if (num_of_succ_commited)
            {
                // partially
                commit_status = 3;
            }
        }
        else if (num_of_succ_commited)
        {
            commit_status = 2;
        }

        // set a finish time
        commitItem->add64("t2"sv, getTimeMilliseconds());
        commitItem->add("s"sv, status);

        // store commit status
        pathRoot->add("commit_status"sv, static_cast<int>(commit_status));
        m_index->add("commit_status"sv, static_cast<int>(calculateCommitStatus()));

        changeIndex();
        return true;
    }

    return false;
}

bool SomiStorageStudyDisk::commitImage(const std::string& transactionUid, const std::string& image_uid, Uint16 status)
{
    somi::list suc, fail;

    if (status > 0)
    {
        fail.Add(image_uid, status);
    }
    else
    {
        suc.Add(image_uid, "0");
    }
    return commitImages(transactionUid, suc, fail);
}

bool SomiStorageStudyDisk::commitImages(const std::string& transactionUid, somi::list& success, somi::list& fail)
{
    if (isReadOnly())
    {
        _somiLOG_ERR("Can't commit image in read-only mode");
        return false;
    }

    const somi::dsi::node* trans_path = NULL;

    // find transaction
    // first iterate over route paths
    const somi::dsi::node* path = m_index->findSubStr("route_paths"sv);

    if (path)
    {
        for (unsigned int i = 0; i < path->get_num_strs(); i++)
        {
            const somi::dsi::node* routeItem = itemToNode(path->get_str(i));

            if (routeItem)
            {
                trans_path = routeItem->findSubStr("commits"sv);

                if (trans_path)
                {
                    trans_path = trans_path->findSubStr(transactionUid);
                    if (trans_path)
                    {
                        break;
                    }
                }
            }
        }
    }

    // did we find it ?
    if (!trans_path)
    {
        // okay, lets check manual sent paths
        path = m_index->findSubStr("send_paths"sv);

        if (!path)
            return false;

        for (unsigned int i = 0; (trans_path == NULL) && (i < path->get_num_strs()); i++)
        {
            const somi::dsi::node* sendItem = itemToNode(path->get_str(i));

            if (sendItem)
            {
                for (unsigned int j = 0; j < sendItem->get_num_strs(); j++)
                {
                    const somi::dsi::node* logItem = itemToNode(sendItem->get_str(j));

                    if (logItem)
                    {
                        trans_path = logItem->findSubStr("commits"sv);

                        if (trans_path)
                        {
                            trans_path = trans_path->findSubStr(transactionUid);
                            if (trans_path)
                            {
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    // did we find it finally?
    if (trans_path)
    {
        std::string_view imageUid, commitStatus;
        bool indexChanged = false;

        _somiVLOG_INFO("Process commitment response %s:%s:%s %u success %u fail objects",
            transactionUid.c_str(),
            getStorageName().c_str(),
            getUID().c_str(),
            static_cast<unsigned int>(success.GetCount()),
            static_cast<unsigned int>(fail.GetCount()));

        success.Start();
        while (success.Next(imageUid, commitStatus))
        {
            somi::dsi::node* image_item = trans_path->findSubStr(imageUid);
            if (image_item)
            {
                image_item->add64("ct"sv, getTimeMilliseconds());
                image_item->add("cs"sv, "0");

                indexChanged = true;
            }
        }

        fail.Start();
        while (fail.Next(imageUid, commitStatus))
        {
            somi::dsi::node* image_item = trans_path->findSubStr(imageUid);
            if (image_item)
            {
                image_item->add64("ct"sv, getTimeMilliseconds());
                image_item->add("cs"sv, commitStatus);

                indexChanged = true;
            }
        }
        if (indexChanged)
        {
            changeIndex();
        }
        return true;
    }
    else
    {
        _somiVLOG_INFO("Failed to process commitment reponse %s:%s:%s %u success %u fail objects",
            transactionUid.c_str(),
            getStorageName().c_str(),
            getUID().c_str(),
            static_cast<unsigned int>(success.GetCount()),
            static_cast<unsigned int>(fail.GetCount()));
    }

    return false;
}

bool SomiStorageStudyDisk::getListOfImageSOPClassesAndTransferSyntaxes(
    std::unordered_map<std::string, std::unordered_map<std::string, int>>& list) const
{
    const somi::dsi::node* imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        _somiVLOG_WARN("Can't get list of sop classes (no images atm), study %s", getUID().c_str());
        return true;
    }

    for (unsigned int i = 0; i < imageList->get_num_strs(); i++)
    {
        somi::dsi::str_item* imageItemStr = imageList->get_str(i);

        if (hasContainer(imageItemStr))
        {
            std::string sopClassUID, transferSyntax;

            sopClassUID = itemToNode(imageItemStr)->findString("sop"sv, "");
            transferSyntax = itemToNode(imageItemStr)->findString("xfr"sv, "");
            if (sopClassUID.length() && transferSyntax.length())
            {
                auto it_class = list.find(sopClassUID);

                if (it_class == list.end())
                {
                    list[sopClassUID] = { { transferSyntax, 1 } };
                }
                else
                {
                    it_class->second.insert({ transferSyntax, 1 });
                }
            }
        }
        else
        {
            auto imageParams = imageList->get_string(imageItemStr);
            if (!imageParams.empty())
            {
                std::string sopClassUID, transferSyntax;
                somi::list aparams;

                aparams.Parse(imageParams, STUDY_IMAGE_PARAMS_DELIMITER);

                sopClassUID = aparams.Find("sop"sv, "");
                transferSyntax = aparams.Find("xfr"sv, "");

                if (sopClassUID.length() && transferSyntax.length())
                {
                    auto it_class = list.find(sopClassUID);

                    if (it_class == list.end())
                    {
                        list[sopClassUID] = { { transferSyntax, 1 } };
                    }
                    else
                    {
                        it_class->second.insert({ transferSyntax, 1 });
                    }
                }
            }
        }
    }

    return true;
}

bool SomiStorageStudyDisk::getLocalAE(somi::net::Address& addr)
{
    std::string dst_addr;
    if (m_index->find("callee"sv, dst_addr))
    {
        addr = { dst_addr };
        return true;
    }

    return false;
}

bool SomiStorageStudyDisk::getSourceAE(somi::net::Address& addr, off_t n)
{
    // search by position will fallback to "caller" if n is wrong or cids is not available
    // we skip n == 0 to get root "caller"
    if (n)
    {
        const somi::dsi::node* cid_paths = m_index->findSubStr("cids"sv);
        if (cid_paths)
        {
            unsigned int nc = cid_paths->get_num_strs();

            if (nc)
            {
                if (n == static_cast<off_t>(-1))
                    n = nc - 1;

                if (n >= 0 && static_cast<unsigned int>(n) < nc)
                {
                    somi::dsi::str_item* cid_path = cid_paths->get_str(static_cast<unsigned int>(n));
                    const somi::dsi::node* cidItem = itemToNode(cid_path);
                    if (cidItem)
                    {
                        std::string src_addr;
                        if (cidItem->find("caller"sv, src_addr))
                        {
                            addr = { src_addr };
                            return true;
                        }
                    }
                }
            }
        }
    }

    std::string src_addr;
    if (m_index->find("caller", src_addr))
    {
        addr = { src_addr };
        return true;
    }

    return false;
}

bool SomiStorageStudyDisk::getSourceCID(uint64_t& cid, off_t n)
{
    cid = 0;

    // search by position will fallback to src_ae if n is wrong or cids is not available
    if (n)
    {
        const somi::dsi::node* cid_paths = m_index->findSubStr("cids"sv);
        if (cid_paths)
        {
            unsigned int nc = cid_paths->get_num_strs();

            if (nc)
            {
                if (n == static_cast<off_t>(-1))
                    n = nc - 1;

                if (n >= 0 && static_cast<unsigned int>(n) < nc)
                {
                    const somi::dsi::str_item* cid_path = cid_paths->get_str(static_cast<unsigned int>(n));
                    auto cid_name = cid_paths->get_str_name(cid_path);
                    if (!cid_name.empty())
                    {
                        cid = ostr2uint64(cid_name);

                        return true;
                    }
                }
            }
        }
    }

    cid = m_index->findu64("cid"sv);

    return cid == 0 ? false : true;
}

void SomiStorageStudyDisk::changeIndex()
{
    // db will be flushed on study unlock
    uint64_t now = getUpTimeSeconds();

    if (m_db_changed == 0)
        m_db_changed = now;

    if (m_num_db_changes == 0)
    {
        // restart index reload timer
        m_inmemory_db_timestamp = now;
    }
    m_num_db_changes = m_num_db_changes + 1;
}

bool SomiStorageStudyDisk::reloadIndex()
{
    std::unique_ptr<somi::dsi::node> new_index = std::make_unique<somi::dsi::node>();

    if (!new_index->read(getIndexFilePath(), true).good())
    {
        _somiVLOG_ERR("Can't reload index for study %s (%s)", getUID().c_str(), getIndexFilePath().c_str());
        return false;
    }
    m_db_changed = 0;
    m_num_db_changes = 0;
    m_inmemory_db_timestamp = getUpTimeSeconds();

    m_index = std::move(new_index);

    return true;
}

bool SomiStorageStudyDisk::flushIndex(bool force)
{
    if (!force && isReadOnly())
    {
        _somiVLOG_ERR("Unable to flush read-only study %s index (%s)", getUID().c_str(), getIndexFilePath().c_str());
        return false;
    }

    if (m_db_changed)
    {
        m_index->add64("modified"sv, getTimeMilliseconds());

        if (!m_index->write(getIndexFilePath(), true, true).good())
        {
            int errsv = errno;
            _somiVLOG_ERR("Failed to write study %s index (%s) errno=%d errorstr=%s",
                getUID().c_str(),
                getIndexFilePath().c_str(),
                errsv,
                deStrerror(errsv).c_str());
            return false;
        }

        m_db_changed = 0;
    }

    if (m_num_db_changes && (getUpTimeSeconds() - m_inmemory_db_timestamp) > STORAGE_INDEX_INMEMORY_CHANGES_TIMEOUT)
    {
        // time to reload index and defragment memory
        if (!reloadIndex())
        {
            // prevent reload even if failed
            m_inmemory_db_timestamp = getUpTimeSeconds();
        }
    }

    return true;
}

std::unique_ptr<SomiStorageImage> SomiStorageStudyDisk::allocImage(bool dsi, std::string SOPInstanceUID, bool toUTF8) const
{
    if (SOPInstanceUID.length() == 0)
    {
        if (!m_index)
            return NULL;

        const somi::dsi::tag_item* instanceUidTag = m_index->findTag(0x00080018);
        if (instanceUidTag)
        {
            m_index->getString(instanceUidTag, SOPInstanceUID);
        }
    }

    if (SOPInstanceUID.length() != 0)
    {
        std::string path_dicom
            = somi::fsutil::addElementToFilePath(m_datasetPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dcm");
        std::string path_dsi
            = somi::fsutil::addElementToFilePath(m_metadataPath, SomiStorageStudyDisk::uidToName(SOPInstanceUID) + ".dsi");

        if (dsi)
        {
            if (toUTF8)
            {
                somi::intl::dsi::node* object = new somi::intl::dsi::node();
                if (object->read(path_dsi, true).good())
                {
                    object->initCS();

                    SomiStorageImageDisk* image = new SomiStorageImageDisk(SOPInstanceUID, object);

                    image->setPathDicom(path_dicom);
                    image->setPathDSI(path_dsi);

                    return std::unique_ptr<SomiStorageImage>(image);
                }
                else
                {
                    _somiVLOG_ERR("Failed to read %s", path_dsi.c_str());
                }
                delete object;
            }
            else
            {
                somi::dsi::node* object = new somi::dsi::node();
                if (object->read(path_dsi, true).good())
                {
                    SomiStorageImageDisk* image = new SomiStorageImageDisk(SOPInstanceUID, object);

                    image->setPathDicom(path_dicom);
                    image->setPathDSI(path_dsi);

                    return std::unique_ptr<SomiStorageImage>(image);
                }
                else
                {
                    _somiVLOG_ERR("Failed to read %s", path_dsi.c_str());
                }
                delete object;
            }
        }
        else
        {
            DcmFileFormat* object = new DcmFileFormat();
            if (object->loadFile(path_dicom.c_str(), EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect).good())
            {
                SomiStorageImageDisk* image = new SomiStorageImageDisk(SOPInstanceUID, object);

                image->setPathDicom(path_dicom);
                image->setPathDSI(path_dsi);

                return std::unique_ptr<SomiStorageImage>(image);
            }
            else
            {
                _somiVLOG_ERR("Failed to read %s", path_dicom.c_str());
            }
            delete object;
        }
    }

    return NULL;
}

OFCondition SomiStorageStudyDisk::updateObject(
    std::string InstanceUID, const std::function<bool(const DcmDataset& dset, SomiStorageObjectUpdater& updater)>& handler)
{
    if (isReadOnly())
        return EC_IllegalCall;

    if (!getStorage())
        return EC_IllegalCall;

    class _updater : public SomiStorageObjectUpdater, public SomiLogger
    {
    public:
        _updater(std::unique_ptr<DcmSpecificCharacterSet> charset, std::vector<std::unique_ptr<somi::data::object>>&& data)
        : m_data(std::move(data))
        , m_charset(std::move(charset))
        {
            m_changed.resize(m_data.size(), false);
        }

        bool changed(size_t n) const
        {
            if (n >= m_changed.size())
                return false;
            return m_changed[n];
        }

        OFCondition eraseDicomTag(std::string path) override
        {
            somi::dicom::Path dcm_path;

            if (dcm_path.parse(path, false).good())
            {
                if (!valid(dcm_path))
                    return EC_InvalidValue;

                for (size_t i = 0; i != m_data.size(); i++)
                {
                    if (m_data[i])
                    {
                        if (m_data[i]->removeElement(dcm_path).good())
                        {
                            m_changed[i] = true;
                        }
                    }
                }
            }
            else
                return EC_InvalidValue;

            return EC_Normal;
        }

        OFCondition modifyDicomTag(std::string path, const std::string& value) override
        {
            somi::dicom::Path dcm_path;

            if (dcm_path.parse(path, false).good())
            {
                if (!valid(dcm_path))
                    return EC_InvalidValue;

                for (size_t i = 0; i != m_data.size(); i++)
                {
                    auto e = m_data[i]->getElement(dcm_path);
                    if (!e)
                        continue;

                    DcmEVR evr = e->getEVR();

                    if (m_charset
                        && (evr == EVR_LT || evr == EVR_LO || evr == EVR_CS || evr == EVR_PN || evr == EVR_SH || evr == EVR_ST
                            || evr == EVR_UC || evr == EVR_UT))
                    {
                        std::string enc_value;

                        OFCondition cond = m_charset->convertString(value, enc_value);
                        if (cond.good())
                        {
                            if (m_data[i]->setElement(dcm_path, enc_value).good())
                            {
                                m_changed[i] = true;
                            }
                        }
                        else
                        {
                            _somiVLOG_ERR("failed to convert string [%s] from encoding %s to encoding %s: %s",
                                value.c_str(),
                                m_charset->getSourceCharacterSet().c_str(),
                                m_charset->getDestinationCharacterSet().c_str(),
                                cond.text());
                            break;
                        }
                    }
                    else
                    {
                        if (m_data[i]->setElement(dcm_path, value).good())
                        {
                            m_changed[i] = true;
                        }
                    }
                }
            }
            else
                return EC_InvalidValue;

            return EC_Normal;
        }

        OFCondition insertDicomTag(std::string path, const std::string& value) override
        {
            somi::dicom::Path dcm_path;

            if (dcm_path.parse(path, false).good())
            {
                if (!valid(dcm_path))
                    return EC_InvalidValue;

                DcmEVR evr = EVR_UNKNOWN;

                if (dcm_path.nodes().size())
                {
                    const auto& node_ = dcm_path.nodes().back();
                    DcmTag tag(node_.getGroup(), node_.getElement(), node_.getEVR());
                    if (tag.isUnknownVR())
                        tag.lookupVRinDictionary();
                    evr = tag.getEVR();
                }

                for (size_t i = 0; i != m_data.size(); i++)
                {
                    if (m_charset
                        && (evr == EVR_LT || evr == EVR_LO || evr == EVR_CS || evr == EVR_PN || evr == EVR_SH || evr == EVR_ST
                            || evr == EVR_UC || evr == EVR_UT))
                    {
                        std::string enc_value;

                        OFCondition cond = m_charset->convertString(value, enc_value);
                        if (cond.good())
                        {
                            if (m_data[i]->setElement(dcm_path, enc_value).good())
                            {
                                m_changed[i] = true;
                            }
                        }
                        else
                        {
                            _somiVLOG_ERR("failed to convert string [%s] from encoding %s to encoding %s: %s",
                                value.c_str(),
                                m_charset->getSourceCharacterSet().c_str(),
                                m_charset->getDestinationCharacterSet().c_str(),
                                cond.text());
                            break;
                        }
                    }
                    else
                    {
                        if (m_data[i]->setElement(dcm_path, value).good())
                        {
                            m_changed[i] = true;
                        }
                    }
                }
            }
            else
                return EC_InvalidValue;

            return EC_Normal;
        }

    private:
        std::vector<std::unique_ptr<somi::data::object>> m_data;
        std::vector<bool> m_changed;
        std::unique_ptr<DcmSpecificCharacterSet> m_charset;

        bool valid(const somi::dicom::Path& path)
        {
            if (path.nodes().size() == 1)
            {
                Uint32 tag = (static_cast<Uint32>(path.nodes().front().getGroup()) << 16) | path.nodes().front().getElement();
                if (tag == 0x00080018 || tag == 0x0020000d || tag == 0x0020000e)
                    return false;
            }
            return true;
        }

    protected:
    };

    std::vector<std::unique_ptr<somi::data::object>> data;

    std::unique_ptr<SomiStorageImage> object = allocImage(false, InstanceUID, false);

    if (!object || !object->getDicom() || !object->getDicom()->getDataset())
        return EC_InvalidValue;

    // first is an object dicom
    data.push_back(std::make_unique<somi::data::object>(object->getDicom()));

    std::unique_ptr<SomiStorageImage> index = allocImage(true, InstanceUID, false);

    if (!index || !index->getDSI())
        return EC_InvalidValue;

    somi::dsi::node prev_index(*index->getDSI());

    if (getIndexInstanceUid() == InstanceUID)
    {
        // second is a study index
        if (m_index)
        {
            data.push_back(std::make_unique<somi::data::object>(m_index.get()));
        }
    }

    // initialize charset encoder
    // we have to convert data from UTF-8 to the encoding selected by dicom object
    std::unique_ptr<DcmSpecificCharacterSet> _charset = std::make_unique<DcmSpecificCharacterSet>();

    // we expect input data (from IPC) in UTF-8
    std::string fromCharset = "ISO_IR 192";

    std::string toCharset;

    if (object->getDicom()
            ->getDataset()
            ->findAndGetOFStringArray(DCM_SpecificCharacterSet, toCharset, false /*searchIntoSub*/)
            .bad()
        || !toCharset.length())
    {
        toCharset = getDefaultCharacterSet();
    }

    if (!toCharset.length())
    {
        toCharset = "ISO_IR 100";
    }

    if (fromCharset == toCharset || _charset->selectCharacterSet(fromCharset, toCharset).bad())
    {
        _charset.reset();
    }

    _updater u(std::move(_charset), std::move(data));

    chainLog(u);

    handler(*object->getDicom()->getDataset(), u);

    if (u.changed(0))
    {
        DcmFileFormat* dff = object->getDicom();
        // flush image back to storage
        E_TransferSyntax xfer = dff->getDataset()->getOriginalXfer();

        // store file either with meta header or as pure dataset
        std::string tmpFileName = somi::fsutil::getTempFileName(getStorage()->getIncomingPath());

        OFCondition cond = dff->saveFile(tmpFileName.c_str(), xfer, EET_ExplicitLength);
        if (cond.good())
        {
            cond = getStorage()->replaceImage(false, somi::net::DicomSession(), this, InstanceUID, tmpFileName, dff, {});
        }
        else
        {
            _somiVLOG_ERR("cannot write DICOM file: %s: %s", tmpFileName.c_str(), cond.text());
        }

        if (tmpFileName.length() && somi::fsutil::pathExists(tmpFileName))
        {
            ::unlink(tmpFileName.c_str());
        }
        if (cond.bad())
            return cond;
    }

    if (u.changed(1))
    {
        // activate index is changed flag
        changeIndex();

        if (getStorage())
            getStorage()->updateStudyDbRecord(*this, &prev_index);
    }

    return EC_Normal;
}
