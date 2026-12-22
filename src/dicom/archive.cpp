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

#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcwcache.h>
#include <somi/dicom/dcfilefo.h>
#include <somi/dicom/archive.h>
#include <somi/dcmstdstrm.h>
#include <somi/net/address.h>
#include <somi/stringtemplate/string_template.h>
#include <somi/logfactory.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/dicom/datastorage.h>
#include <somi/dicom/dicomdirmanager.h>
#include <somi/dicom/error.h>
#include <somi/dicom/file_container.h>
#include <somi/dicom/file_tpl_parser_handler.h>
#include <somi/utils/list.h>
#include <iostream>
#include <list>
#include <regex>
#include <initializer_list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{
namespace lua
{
class IInterpreterCreator;
}  // namespace lua
}  // namespace somi


// deArchive implementation.

SomiArchive::SomiArchive(const SomiLogger& logger,
    const std::string& workPath,
    somi::lua::IInterpreterCreator* scripting,
    const somi::net::Address& address)
: SomiLogger(logger)
, m_scripting(scripting)
, m_address(address)
, m_parser_process_handler(logger, scripting, address)
, m_workPath(workPath)
{
    m_templated_path_parts = m_address.query().components();
}

SomiArchive::~SomiArchive()
{
    _somiLOG_DEBUG("deArchive::~deArchive");
    close();
}

OFCondition SomiArchive::check()
{
    auto cond = createStorageInstance();
    if (cond.bad())
    {
        return cond;
    }
    return m_storage->check(m_address);
}

OFCondition SomiArchive::open(DcmDataset* dataset)
{
    _somiLOG_DEBUG("deArchive::open");

    somi::grammar::stringtemplate::Parser parser(dataset, &m_parser_process_handler);
    if (!parser.parse(m_templated_path_parts.front()))
    {
        _somiVLOG_ERR("deArchive::open: malformed template in path: [%s], error [%s]",
            m_templated_path_parts.front().c_str(),
            parser.getError().c_str());
        return EC_PathParserError;
    }

    if (!m_container)
    {
        createContainerInstance(dataset, parser.getResult());
    }

    auto cond = m_container->open(parser.getResult());
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::open m_container->open failed: %s", cond.text());
        return cond;
    }

    return EC_Normal;
}

OFCondition SomiArchive::add(DcmDataset* dataset)
{
    std::string doc_path, app_profile;
    auto cond = buildDocPath(dataset, doc_path, app_profile);
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::add buildDocPath failed: %s", cond.text());
        return cond;
    }

    static const std::string dicomdir_marker = "DICOMDIR";
    static const std::regex self_regex("/DICOMDIR$|^DICOMDIR$");
    if (std::regex_search(doc_path, self_regex))  // check if it is a DICOMDIR path
    {
        auto pos_dicomdir_marker = doc_path.rfind(dicomdir_marker);
        if (pos_dicomdir_marker > 0 && doc_path[pos_dicomdir_marker - 1] == '/')
        {
            pos_dicomdir_marker--;
        }
        doc_path.erase(pos_dicomdir_marker);

        cond = processDicomdir(dataset, doc_path, app_profile);
        if (cond.bad())
        {
            _somiVLOG_ERR("deArchive::add processDicomdir failed: %s", cond.text());
            return cond;
        }
    }
    else
    {
        cond = storeDocument(dataset, doc_path);
        if (cond.bad())
        {
            _somiVLOG_ERR("deArchive::add storeDocument failed: %s", cond.text());
            return cond;
        }
    }

    return EC_Normal;
}

OFCondition SomiArchive::commit()
{
    std::list<OFCondition> conditions;
    for (auto& it : m_dicomdir_manager)
    {
        auto cond = it.second->saveDicomdir();
        if (cond.bad())
        {
            _somiVLOG_ERR("deArchive::commit saveDicomdir error: %s", cond.text());
            conditions.push_back(cond);
        }
    }
    m_dicomdir_manager.clear();
    return conditions.empty() ? EC_Normal : conditions.front();
}

OFCondition SomiArchive::close()
{
    _somiLOG_DEBUG("deArchive::close");
    OFCondition cond = EC_Normal;
    if (m_container)
    {
        cond = m_container->close();
        m_container.reset();
    }
    return cond;
}

bool SomiArchive::getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent)
{
    if (m_container)
    {
        return m_container->getPeerStatistics(bytesReceived, bytesSent);
    }
    else
    {
        return false;
    }
}

void SomiArchive::setAWSAuthKey(const std::string& access_key, const std::string& secret_access_key)
{
    m_access_key_id = access_key;
    m_secret_access_key = secret_access_key;
}

void SomiArchive::setAWSSessionToken(const std::string& session_token)
{
    m_session_token = session_token;
}

void SomiArchive::setTrustedCertFiles(const somi::list& trusted_cert_files)
{
    m_trusted_cert_files = trusted_cert_files;
}

void SomiArchive::setClientCertFile(const char* client_cert_file)
{
    m_client_cert_file = client_cert_file;
}

void SomiArchive::setClientKeyFile(const char* client_key_file)
{
    m_client_key_file = client_key_file;
}

void SomiArchive::setClientKeyPassword(const char* client_key_password)
{
    m_client_key_password = client_key_password;
}

void SomiArchive::setTLSProfile(DcmTLSSecurityProfile tls_profile)
{
    m_tls_profile = tls_profile;
}

OFCondition SomiArchive::createStorageInstance()
{
    if (m_templated_path_parts.empty())
    {
        _somiLOG_ERR("deArchive::createContainer: templated_paths is empty");
        return EC_PathParserError;
    }

    // create data storage instance
    switch (m_address.scheme().typeof())
    {
        case somi::net::Scheme::Type::file:
        {
            m_storage = SomiFileSystemStorage::createInstance(*this, m_workPath);
            break;
        }
        case somi::net::Scheme::Type::aws_s3:
        case somi::net::Scheme::Type::s3:
        {
            if (m_access_key_id.empty())
            {
                _somiLOG_ERR("deArchive::createStorageInstance: accessKeyId is empty");
                return EC_AccessCredentialsError;
            }

            if (m_secret_access_key.empty())
            {
                _somiLOG_ERR("deArchive::createStorageInstance: secretAccessKey is empty");
                return EC_AccessCredentialsError;
            }

            if (m_session_token.empty())
            {
                _somiLOG_WARN("deArchive::createStorageInstance: sessionToken is empty, continue without it");
            }

            m_storage = SomiS3Storage::createInstance(*this, m_workPath, m_access_key_id, m_secret_access_key, m_session_token);
            break;
        }
        default:
        {
            _somiVLOG_ERR("deArchive::createStorageInstance: unsupported scheme: [%s]", m_address.scheme().toString().c_str());
            return EC_UnsupportedScheme;
        }
    }

    return EC_Normal;
}

OFCondition SomiArchive::createContainerInstance(DcmDataset* /*dataset*/, const std::string& path)
{
    if (!m_storage)
    {
        _somiLOG_ERR("deArchive::createContainerInstance: storage is not created");
        return EC_InternalError;
    }

    // check if it is a zip archive
    static const std::regex self_regex(".+\\.zip$", std::regex_constants::icase);
    const auto is_zip = std::regex_search(path, self_regex);

    if (is_zip && m_address.scheme().typeof() != somi::net::Scheme::Type::file)
    {
        _somiLOG_ERR("deArchive::createContainerInstance: zip archive can be only on a local file system");
        return EC_IncompatibleScheme;
    }

    if (is_zip)
    {
        // it is a zip archive
        m_container = SomiZipFileContainer::createInstance(*this, m_storage);
    }
    else
    {
        // it is a file system
        m_container = SomiFileSystemContainer::createInstance(*this, m_storage);
    }
    return EC_Normal;
}

OFCondition SomiArchive::processDicomdir(DcmDataset* dataset, const std::string& doc_path, const std::string& app_profile)
{
    OFCondition cond = EC_Normal;

    auto it = m_dicomdir_manager.find(doc_path);
    if (it == m_dicomdir_manager.end())
    {
        auto pair = m_dicomdir_manager.emplace(doc_path, std::make_unique<SomiDicomDirManager>(*this, m_workPath, m_container));
        it = pair.first;
        cond = it->second->loadDicomdir(doc_path, app_profile);
        if (cond.bad())
        {
            _somiVLOG_ERR("deArchive::processDicomdir loadDicomdir failed: %s", cond.text());
            m_dicomdir_manager.erase(it);
            return cond;
        }
    }

    auto short_name = buildShortName(dataset);
    cond = it->second->addFileToDicomdir(dataset, short_name);
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::processDicomdir addFileToDicomdir failed: %s", cond.text());
        return cond;
    }

    cond = storeDocument(dataset, doc_path + "/" + SomiDicomDirManager::getDicomDataInternalPath() + "/" + short_name);
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::processDicomdir storeDocument failed: %s", cond.text());
        return cond;
    }

    return cond;
}

OFCondition SomiArchive::buildDocPath(DcmDataset* dataset, std::string& doc_path, std::string& app_profile)
{
    if (m_templated_path_parts.size() > 1)
    {
        somi::grammar::stringtemplate::Parser parser(dataset, &m_parser_process_handler);
        if (!parser.parse(m_templated_path_parts[1]))
        {
            _somiVLOG_ERR("deArchive::buildDocPath: path [%s], parser error: [%s]",
                m_templated_path_parts[1].c_str(),
                parser.getError().c_str());
            return EC_PathParserError;
        }
        doc_path = parser.getResult();
        app_profile = parser.getAppProfile();
        _somiVLOG_DEBUG("deArchive::buildDocPath: doc_path: [%s], app_profile: [%s]", doc_path.c_str(), app_profile.c_str());
        return EC_Normal;
    }
    else
    {
        // set doc_path to default value
        std::string sopInstanceUID;
        if (dataset->findAndGetOFStringArray(DCM_SOPInstanceUID, sopInstanceUID).good() && !sopInstanceUID.empty())
        {
            doc_path = sopInstanceUID + ".dcm";
            return EC_Normal;
        }
        _somiLOG_ERR("deArchive::buildDocPath: can't find SOPInstanceUID");
    }
    return EC_IllegalCall;
}

std::string SomiArchive::buildShortName(DcmDataset* dataset)
{
    std::string result;
    result.reserve(32);
    std::hash<std::string> hasher;

    std::string studyInstanceUID, seriesInstanceUID, sopInstanceUID;
    std::string src_name;
    src_name.reserve(256);
    if (dataset->findAndGetOFStringArray(DCM_StudyInstanceUID, studyInstanceUID).good())
    {
        src_name += studyInstanceUID;
        src_name += "/";
    }
    if (dataset->findAndGetOFStringArray(DCM_SeriesInstanceUID, seriesInstanceUID).good())
    {
        src_name += seriesInstanceUID;
        src_name += "/";
    }
    if (dataset->findAndGetOFStringArray(DCM_SOPInstanceUID, sopInstanceUID).good())
    {
        src_name += sopInstanceUID;
        src_name += "/";
    }

    auto h = hasher(src_name);
    for (int n : { 5, 8 })
    {
        for (int i = 0; i < n; i++)
        {
            char r = static_cast<char>(h % 37);
            if (r < 10)
            {
                result += static_cast<char>('0' + r);
            }
            else if (r < 36)
            {
                result += static_cast<char>('A' + r - 10);
            }
            else
            {
                result += '_';
            }
            h /= 37;
        }
        result += "/";
    }
    return result.erase(result.size() - 1);  // remove last '/'
}

OFCondition SomiArchive::storeDocument(DcmDataset* dataset, const std::string& doc_path)
{
    OFCondition cond = m_container->beginDocument(doc_path, SomiContainer::Mode::Write);
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::storeDocument m_container->beginDocument failed: %s", cond.text());
        return cond;
    }

    {
        // создаём класс работы с файлом без копирования данных
        // TODO: решить вопрос с наполнением MetaInfo
        somi::dicom::DcmFileFormatHolder dff(dataset);

        // stream scope
        SomiDcmStdOutputStream dcm_ostream(m_container->getOstream());
        DcmWriteCache wcache;
        dff.transferInit();
        cond = dff.write(dcm_ostream,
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
        if (cond.bad())
        {
            _somiVLOG_ERR("deArchive::storeDocument study->write failed: %s", cond.text());
            return cond;
        }
    }
    m_container->getOstream().flush();  // mandatory!
    cond = m_container->endDocument();
    if (cond.bad())
    {
        _somiVLOG_ERR("deArchive::storeDocument m_container->endDocument failed: %s", cond.text());
        return cond;
    }
    return EC_Normal;
}
