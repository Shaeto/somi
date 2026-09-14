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

#ifndef NSSOMI_ARCHIVE_H
#define NSSOMI_ARCHIVE_H

#include <somi/dicom/error.h>

#include <somi/interface/scripting.h>
#include <somi/net/address.h>

#include <somi/dicom/file_container.h>
#include <somi/dicom/file_tpl_parser_handler.h>
#include <somi/dicom/dicomdirmanager.h>

#include <somi/logfactory.h>
#include <somi/dataobj.h>

#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmtls/tlsciphr.h>

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <mutex>

class SomiArchive : public SomiLogger
{
public:
    SomiArchive(const SomiLogger& logger,
        const std::string& workPath,
        somi::lua::IInterpreterCreator* scripting,
        const somi::net::Address& address);

    ~SomiArchive() override;

    /**
     * Check if the target url/storage is available.
     * @return OFCondition object.
     */
    OFCondition check();

    /**
     * Open archive for adding study data.
     *
     * @return OFCondition object.
     */
    OFCondition open(DcmDataset* dataset);

    /**
     * Add study data to archive.
     * @param study A study from which we can take additional parameters and variables.
     * @return OFCondition object.
     */
    OFCondition add(DcmDataset* dataset);

    /**
     * Commit changes with provides uids.
     * @return OFCondition object.
     */
    OFCondition commit();

    /**
     * Close the archive. All the temporary data must be flushed and cleared.
     * @return OFCondition object.
     */
    OFCondition close();

    /**
     * Get traffic statistics
     */
    bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent);

    /**
     * Set accessKey & secretAccesKey for AWS
     * @param access_key access key
     * @param secret_access_key secret access key
     * @see https://docs.aws.amazon.com/AmazonS3/latest/userguide/auth-request-sig-v2.html
     * @see https://docs.aws.amazon.com/AmazonS3/latest/API/sig-v4-authenticating-requests.html
     */
    void setAWSAuthKey(const std::string& access_key, const std::string& secret_access_key);

    /**
     * Set session token when using temporary credentials.
     * @param session_token session token obtains as a part of temporary credentials
     *                     along with the accessKey and secretAccessKey.
     */
    void setAWSSessionToken(const std::string& session_token);

    /**
     * Set trusted root certificates
     * @param trusted_cert_files trusted root certificates
     */
    void setTrustedCertFiles(const somi::list& trusted_cert_files);

    /**
     * Set client certificate
     * @param client_cert_file path to the client certificate
     */
    void setClientCertFile(const char* client_cert_file);

    /**
     * Set client key
     * @param client_cert_file path to the client key file
     */
    void setClientKeyFile(const char* client_key_file);

    /**
     * Set client key password
     * @param client_key_password password for the client key file
     */
    void setClientKeyPassword(const char* client_key_password);

    /**
     * Set TLS profile
     * @param tls_profile TLS profile
     */
    void setTLSProfile(DcmTLSSecurityProfile tls_profile);

private:
    typedef std::unordered_map<std::string, std::unique_ptr<SomiDicomDirManager>> TDicomdirManagerMap;

    somi::lua::IInterpreterCreator* m_scripting;

    const somi::net::Address m_address;

    // AWS credentials
    std::string m_access_key_id, m_secret_access_key, m_session_token;
    // Trusted root certificates
    somi::list m_trusted_cert_files;
    // Client certificate
    std::string m_client_cert_file, m_client_key_file, m_client_key_password;
    // TLS profile
    DcmTLSSecurityProfile m_tls_profile;
    //
    std::vector<std::string> m_templated_path_parts;
    std::shared_ptr<SomiContainer> m_container;
    std::shared_ptr<SomiDataStorage> m_storage;
    TDicomdirManagerMap m_dicomdir_manager;
    SomiFileTplParserHandler m_parser_process_handler;
    const std::string m_workPath;

    /**
     * Create storage instance for the archive.
     * @return OFCondition object.
     */
    OFCondition createStorageInstance();

    /**
     * Create container instance for the archive.
     * @param dataset Dataset from which we can take the content.
     * @param path Internal path where the container data must be stored.
     * @return OFCondition object.
     */
    OFCondition createContainerInstance(DcmDataset* dataset, const std::string& path);

    /**
     * Process DICOMDIR mode.
     * @param dataset A study from which we can take the content.
     * @param doc_path Path to the document related to the container.
     * @param app_profile Application profile (for DICOMDIR).
     * @return OFCondition object.
     */
    OFCondition processDicomdir(DcmDataset* dataset, const std::string& doc_path, const std::string& app_profile);

    /**
     * Build path to the document.
     * @param dataset Dataset from which we can take the content.
     * @param doc_path Path to the document related to the container.
     * @param app_profile Application profile (for DICOMDIR).
     * @return OFCondition object.
     */
    OFCondition buildDocPath(DcmDataset* dataset, std::string& doc_path, std::string& app_profile);

    /**
     * Build short name for the document.
     * @param dataset A datset from which we can take the content.
     * @return Short name for the document.
     */
    std::string buildShortName(DcmDataset* dataset);

    /**
     * Store document to the container.
     * @param dataset A dataset from which we can take the content.
     * @param doc_path Path to the document related to the container.
     * @return OFCondition object.
     */
    OFCondition storeDocument(DcmDataset* dataset, const std::string& doc_path);

    /**
     * Run Lua script taken from <SCRIPT>...</SCRIPT> tags in path template.
     * @param dataset Dataset from which we can take the content.
     * @param lua_script Lua script to run.
     * @param output Output of the script.
     * @return OFCondition object EC_Normal or error.
     */
    OFCondition scriptHandler(DcmDataset* dataset, const std::string& lua_script, std::string& output);

    /**
     * Extract DICOM tag value from the dataset and put it to the output.
     * @param dataset Dataset from which we can take the tag value.
     * @param dicom_tag DICOM tag name to extract.
     * @param dicom_tag_value Output of the tag value.
     * @return OFCondition object EC_Normal or error
     */
    OFCondition dicomaddrHandler(DcmDataset* dataset, const std::string& dicom_tag, std::string& dicom_tag_value);
};
#endif
