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

#ifndef NSSOMI_DATA_OBJECT_H
#define NSSOMI_DATA_OBJECT_H

#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
#include <somi/dsi.h>
#include <somi/net/session.h>
#endif

#include <somi/dicom/path.h>
#include <variant>
#include <stdint.h>

class DcmElement;
class DcmDataset;
class DcmMetaInfo;
class DcmFileFormat;
class DcmTag;
class DcmItem;

namespace somi
{

namespace data
{

class element
{
public:
public:
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    element(somi::dsi::node* obj, somi::dsi::tag_item* e);
    element(somi::dsi::node* obj, somi::dsi::str_item* e);
#endif
    element(DcmElement* e);

    bool isLeaf() const;
    std::string getName() const;
    OFCondition getAsBytes(std::string& data, long pos) const;
    OFCondition getAsString(std::string& str, long pos) const;
    DcmTag getTag() const;
    DcmEVR getEVR() const;
    DcmVR getVR() const;
    unsigned int getVM() const;
    Uint16 getGTag() const;
    Uint16 getETag() const;
    Uint32 getLength() const;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::node* getDsiTagOwner() const;
    somi::dsi::node* getDsiSubTag() const;
    somi::dsi::tag_item* getDsiTag() const;
#endif
    DcmElement* getElement() const;

protected:
private:
    DcmElement* m_elem;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::node* m_obj;
    somi::dsi::str_item* m_str_item;
    somi::dsi::tag_item* m_tag_item;
#endif
};

class object
{
public:
    enum match_result
    {
        morNotFound = -1,
        morEmpty,
        morFound
    };

    using get_result_type = std::variant<std::monostate, std::string, int64_t, uint64_t, double>;

    object() noexcept;
    object(DcmFileFormat* dff, const char* storageName = nullptr, bool free_at_exit = false) noexcept;
    object(
        DcmDataset* dset, DcmMetaInfo* dmeta = nullptr, const char* storageName = nullptr, bool free_at_exit = false) noexcept;
    object(DcmItem* item, bool free_at_exit = false) noexcept;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    object(somi::dsi::node* dsi, const char* storageName = nullptr, bool free_at_exit = false) noexcept;
#endif
    object(const object& that) noexcept;
    object(object&& that) noexcept;
    object(const DcmDataset& data) noexcept : object(new DcmDataset(data), nullptr, nullptr, true) {};

    object& operator=(const object& that);

    virtual ~object();

    // обход всех конечных узлов пути с целью чтения
    // @param path    - шаблон полного пути до конечного элемента
    // @param cur_pos - текущее положение курсора корня пути
    // @param create  - флаг разрешающий создавать цепочку при её отсутствии
    // @param func    - функтор принимающий набор данных и полный путь до элемента
    OFCondition iterate_ro(somi::dicom::Path& path,
        size_t cur_pos,
        const std::function<bool(const somi::dicom::Path& path, const object& dataset)>& func) const;

    // обход всех конечных узлов пути с целью модификации
    // @param path    - шаблон полного пути до конечного элемента
    // @param cur_pos - текущее положение курсора корня пути
    // @param create  - флаг разрешающий создавать цепочку при её отсутствии
    // @param func    - функтор принимающий набор данных и полный путь до элемента
    OFCondition iterate_rw(somi::dicom::Path& path,
        size_t cur_pos,
        const std::function<bool(const somi::dicom::Path& path, object& dataset)>& func);

    bool checkExists(const somi::dicom::Path& path) const;
    bool checkExists(const somi::dicom::PathNode& node) const;
    bool checkExists(const DcmTag& tag) const;

    unsigned long getNumElements() const;
    unsigned long getNumElements(const somi::dicom::Path& path) const;
    unsigned long getNumElements(const somi::dicom::PathNode& node) const;
    unsigned long getNumElements(std::string_view path) const
    {
        return getNumElements(somi::dicom::Path(path));
    }

    std::unique_ptr<element> getElement(unsigned long num) const;
    std::unique_ptr<element> getElement(const somi::dicom::Path& path) const;
    std::unique_ptr<element> getElement(const somi::dicom::PathNode& node) const;
    std::unique_ptr<element> getElement(std::string_view path) const;

    OFCondition getElementAsString(std::string& r, const somi::dicom::Path& path, long pos = -1) const;
    OFCondition getElementAsString(std::string& r, const DcmTag& tag, long pos = -1) const;

    OFCondition getElementAsStrings(std::vector<std::string>& r, const somi::dicom::Path& path) const;
    OFCondition getElementAsStrings(std::vector<std::string>& r, const DcmTag& tag) const;
    OFCondition getElementAsStrings(std::vector<std::string>& r, const std::string& path) const;

    std::string getElementAsString(const DcmTag& tag, long pos = -1) const
    {
        std::string s;
        getElementAsString(s, tag, pos);
        return s;
    }

    match_result getElement(
        std::string_view path, get_result_type& out_result, bool asString = false, DcmEVR* evr = nullptr) const;
    match_result getElement(
        const somi::dicom::Path& path, get_result_type& out_result, bool asString = false, DcmEVR* evr = nullptr) const;
    match_result getElement(
        const somi::dicom::PathNode& node, get_result_type& out_result, bool asString = false, DcmEVR* evr = nullptr) const;
    match_result getElement(const DcmTag& tag, get_result_type& out_result, bool asString = false, DcmEVR* evr = nullptr) const;

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    match_result getDsiNamedElement(const std::string& path, get_result_type& out_result, bool asString = false) const;
#endif

    OFCondition setElement(const somi::dicom::Path& path,
        const std::string& strRes,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);
    OFCondition setElement(std::string_view path,
        const std::string& value,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);
    OFCondition setElement(const somi::dicom::PathNode& tag,
        const std::string& value,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);
    OFCondition setElement(
        const DcmTag& tag, const std::string& value, DcmEVR evr = EVR_UNKNOWN, const bool* checkPrivateReservations = nullptr);

    OFCondition insertElement(const somi::dicom::Path& path,
        const std::string& strRes,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);
    OFCondition insertElement(std::string_view path,
        const std::string& value,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);
    OFCondition insertElement(const somi::dicom::PathNode& tag,
        const std::string& value,
        DcmEVR evr = EVR_UNKNOWN,
        const bool* checkPrivateReservations = nullptr);

    // cppcheck-suppress functionConst
    OFCondition removeElement(long unsigned int, DcmObject** removedElement = nullptr);
    OFCondition removeElement(const somi::dicom::Path& path, DcmObject** removedElement = nullptr);
    OFCondition removeElement(std::string_view path, DcmObject** removedElement = nullptr);
    OFCondition removeElement(const somi::dicom::PathNode& node, DcmObject** removedElement = nullptr);

    OFCondition setPixelData(const somi::dicom::Path& path, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr);
    OFCondition setPixelData(std::string_view path, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr);
    OFCondition setPixelData(
        const somi::dicom::PathNode& node, void* pixData, Uint32 length, E_TransferSyntax trsyn, DcmEVR evr);

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    // copy network parameters from another object
    void setNetworkParams(const object& that);

    // copy network parameters from session object
    void setNetworkParams(const somi::net::DicomSession& session);

    const somi::net::DicomSession& getNetworkParams() const;

    somi::net::DicomSession& setNetworkParams(void)
    {
        return m_session;
    }
#endif

    std::string getInstanceUid() const;
    std::string getSeriesInstanceUid() const;
    std::string getStudyInstanceUid() const;

    const std::string& getStorageName() const;

    static void convertPath(const DcmTag& tag, long pos, somi::dicom::Path& pathInt);

    bool writeXML(std::string fileName) const;
    OFCondition writeDicom(std::string fileName, bool skipPixels) const;
    OFCondition writeDicomWithCurrentTransferSyntax(std::string fileName) const;
    OFCondition readDicom(std::string fileName, bool loadAllDataIntoMemory = false);

    DcmFileFormat* getDff() const
    {
        return m_dff;
    }

    DcmDataset* getDset() const
    {
        if (m_dset)
            return m_dset;
        if (m_dff)
            return m_dff->getDataset();
        return nullptr;
    }

    DcmMetaInfo* getMeta() const
    {
        return m_dmeta;
    }

#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    // return dsi object, reference to m_index if create == false, can return nullptr if source object is not dsi
    // create new dsi object and return pointer if create == true, caller is responsible for deletion
    somi::dsi::node* getDSI(bool create = false) const;
#endif

    bool getFreeAtExit() const
    {
        return m_freeDataAtExit;
    }

    void setFreeAtExit(bool value)
    {
        m_freeDataAtExit = value;
    }

    void setCheckPrivateReservations(bool value)
    {
        m_checkPrivateReservations = value;
    }

    object* attach(const object& that);

    int rejected() const
    {
        return m_rejected;
    }
    void reject(int v)
    {
        m_rejected = v;
    }

    std::string toString() const;

protected:
    void free();

private:
    DcmFileFormat* m_dff;
    DcmDataset* m_dset;
    DcmMetaInfo* m_dmeta;
    DcmItem* m_item;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::dsi::node* m_index;
#endif
    std::string m_storageName;

    int m_rejected;
#ifndef NSSOMI_DATA_OBJECT_EXCLUDE_DSI
    somi::net::DicomSession m_session;
#endif

    bool m_freeDataAtExit;
    bool m_checkPrivateReservations;

    void freeDSet();
    void freeIndex();

    // ссылка на объект подходящий для обращения к узлу
    DcmItem* getDataset(const somi::dicom::PathNode& node) const;
};

}
}
#endif
