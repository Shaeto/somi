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

#ifndef NSSOMI_DICOM_FILE_CONTAINER_H
#define NSSOMI_DICOM_FILE_CONTAINER_H

#include <somi/logfactory.h>
#include <somi/dicom/datastorage.h>
#include <somi/dicom/error.h>
#include <somi/dicom/callback_stream.h>
#include <somi/utils/zip/streaming_zip.h>
#include <somi/net/address.h>

#include <memory>
#include <string>
#include <ostream>

class SomiContainer : public SomiStreamCallback, public SomiLogger
{
public:
    enum class Mode
    {
        /// @brief Read-only mode.
        Read,

        /// @brief Read-Write mode.
        Write
    };

    SomiContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage);

    /**
     * Lock the document.
     * The mutex is specific for storage_path + internal_container_path + doc_name.
     * It CAN be used to avoid simultaneous access to the same document in container,
     * for example, when two or more threads try to save the same DICOMDIR file.
     * Container doesn't use this mechanism, but it can be used by the application.
     * @param doc_name Internal document name.
     */
    virtual void lock(const std::string& doc_name);

    /**
     * Unlock the document.
     * @param doc_name Internal document name.
     * @see lock
     */
    virtual void unlock(const std::string& doc_name);

    /**
     * Check if the target url is available.
     * @param url Target URL (path) where the container data must be stored.
     * @return OFCondition object.
     */
    virtual OFCondition check(const somi::net::Address& url) = 0;

    /**
     * Open this container for I/O.
     * @param path Internal path or file name (in case of ZIP) where the container data must be stored.
     * @return OFCondition object.
     */
    virtual OFCondition open(const std::string& path) = 0;

    /**
     * Start a new document.
     * @param doc_name Internal document name to save a new document.
     * @return OFCondition object.
     */
    virtual OFCondition beginDocument(const std::string& doc_name, Mode mode) = 0;

    /**
     * Store document data.
     * @param data Pointer to the document data block.
     * @param size Document data size.
     * @return OFCondition object.
     */
    virtual OFCondition storeDocument(const uint8_t* data, size_t size) = 0;

    /**
     * Store document data. todo: Should be replaced with better stream imlementagion.
     * @param is Input stream with document data.
     * @return OFCondition object.
     */
    virtual OFCondition storeDocument(std::istream& is);

    /**
     * Read document data.
     * @param data Pointer to the document memory block.
     * @param size Memory block size. On return the size of the read data.
     * @return OFCondition object.
     */
    virtual OFCondition readDocument(uint8_t* data, size_t& size) = 0;

    /**
     * Read document data. todo: Should be replaced with better stream imlementagion.
     * @param os Output stream for document data.
     * @return OFCondition object.
     */
    virtual OFCondition readDocument(std::ostream& os);

    /**
     * Read document size.
     * @param size (output) On return the size of the current document.
     * @return OFCondition object.
     */
    virtual OFCondition readDocumentSize(size_t& size) = 0;

    /**
     * End the document.
     * @return OFCondition object.
     */
    virtual OFCondition endDocument() = 0;

    /**
     * Check if the document exists.
     */
    virtual OFCondition documentExists(const std::string& doc_name) = 0;

    /**
     * Validate saved changes with provides uids.
     * @param saved_item_int_names Internal names of saved items.
     * @param successfully_saved_int_names Internal names of successfully saved items.
     * @return OFCondition object.
     */
    virtual OFCondition validate(
        const std::vector<std::string>& saved_item_int_names, std::vector<std::string>& successfully_saved_int_names)
        = 0;

    /**
     * Close the container.
     * @return OFCondition object.
     */
    virtual OFCondition close() = 0;

    /**
     * Get the container path (related to the storage path).
     * @return Container path.
     */
    virtual const std::string& getContainerPath() const = 0;

    /**
     * Get the output stream.
     * Use this method to write data to the container.
     * Don't forget to call getOstream().flush() after writing before calling other container methods.
     * @return Output stream.
     */
    virtual std::ostream& getOstream();

    /**
     * Get traffic statistics
     */
    virtual bool getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent);

protected:
    std::shared_ptr<SomiDataStorage> m_data_storage;
    SomiStreamWithCallback m_ostream;

    /**
     * @brief Stream callback.
     * @param data Pointer to the data block.
     * @param data_size Data block size.
     * @return the number of processed bytes
     * @see ContainerStreamCallback
     */
    ssize_t onDataAvailable(const uint8_t* data, size_t data_size) override;
};

/// @brief File system container.
class SomiFileSystemContainer : public SomiContainer
{
public:
    SomiFileSystemContainer() = delete;
    SomiFileSystemContainer(const SomiFileSystemContainer&) = delete;

    static std::shared_ptr<SomiContainer> createInstance(
        const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage);

    OFCondition check(const somi::net::Address& url) override;
    OFCondition open(const std::string& path) override;
    OFCondition beginDocument(const std::string& doc_name, Mode mode) override;
    using SomiContainer::storeDocument;
    OFCondition storeDocument(const uint8_t* data, size_t size) override;
    using SomiContainer::readDocument;
    OFCondition readDocument(uint8_t* data, size_t& size) override;
    OFCondition readDocumentSize(size_t& size) override;
    OFCondition endDocument() override;
    OFCondition documentExists(const std::string& doc_name) override;
    OFCondition validate(
        const std::vector<std::string>& saved_item_int_names, std::vector<std::string>& successfully_saved_int_names) override;
    OFCondition close() override;
    const std::string& getContainerPath() const override;

private:
    std::string m_path;
    size_t m_offset;

    SomiFileSystemContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage);
};

/// @brief ZIP file container.
class SomiZipFileContainer : public SomiContainer
{
public:
    SomiZipFileContainer() = delete;
    SomiZipFileContainer(const SomiZipFileContainer&) = delete;
    SomiZipFileContainer& operator=(const SomiZipFileContainer&) = delete;

    static std::shared_ptr<SomiContainer> createInstance(
        const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage);

    OFCondition check(const somi::net::Address& url) override;
    OFCondition open(const std::string& path) override;
    OFCondition beginDocument(const std::string& doc_name, Mode mode) override;
    using SomiContainer::storeDocument;
    OFCondition storeDocument(const uint8_t* data, size_t size) override;
    using SomiContainer::readDocument;
    OFCondition readDocument(uint8_t* data, size_t& size) override;
    OFCondition readDocumentSize(size_t& size) override;
    OFCondition endDocument() override;
    OFCondition documentExists(const std::string& doc_name) override;
    OFCondition validate(
        const std::vector<std::string>& saved_item_int_names, std::vector<std::string>& successfully_saved_int_names) override;
    OFCondition close() override;
    const std::string& getContainerPath() const override;

private:
    std::unique_ptr<SomiStreamingZip> m_zip;
    std::string m_container_path;
    Mode m_mode;

    SomiZipFileContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage);
};

#endif  // NSSOMI_DICOM_FILE_CONTAINER_H