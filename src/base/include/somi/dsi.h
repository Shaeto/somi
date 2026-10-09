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

#ifndef NSSOMI_DATA_SORTED_INDEXED_H
#define NSSOMI_DATA_SORTED_INDEXED_H

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#ifdef HAVE_WINDOWS_H
#include <stdint.h>
#else
#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif
#endif

#ifndef _DSI_NO_DCMTK_
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#endif

#define DSI_FLAG_FREE (static_cast<uint32_t>(1) << 0)
#define DSI_FLAG_SUBITEM (static_cast<uint32_t>(1) << 1)
#define DSI_FLAG_KEYITEM (static_cast<uint32_t>(1) << 2)
#define DSI_FLAG_BIG_ENDIAN (static_cast<uint32_t>(1) << 3)
#define DSI_FLAG_STRING (static_cast<uint32_t>(1) << 4)
#define DSI_FLAG_INTEGER (static_cast<uint32_t>(1) << 5)
#define DSI_FLAG_DOUBLE (static_cast<uint32_t>(1) << 6)
#define DSI_FLAG_BINARY (static_cast<uint32_t>(1) << 7)

#define DSI_FLAG_DSI_OBJ (static_cast<uint32_t>(1) << 8)

#define DSI_FLAG_INT64 (static_cast<uint32_t>(1) << 9)

#define DSI_FLAG_VR_START_BIT 10
#define DSI_FLAG_VR_NUM_BITS 6
#define DSI_FLAG_VR_MASK (((static_cast<uint32_t>(2) << DSI_FLAG_VR_NUM_BITS) - 1) << DSI_FLAG_VR_NUM_BITS)

#define DSI_VALID_SUBITEM (DSI_FLAG_DSI_OBJ | DSI_FLAG_SUBITEM)

#define DSI_MAGIC 0xD51585EB
// version 3, added VR id to tag flag field
#define DSI_CURRENT_VERSION 2
#define DSI_MAX_RECORDS 500000

// DICOM Fast Indexed Tree
// IMPORTANT! DSI files are not compatible for LE<->BE platforms
// 4 bytes [magic number] = 0xD51585EB
// 4 bytes [DSI version] = 1

// first tree item (root)
// {
// <sizeof(int)> bytes [item length] = 0..xxx
// <sizeof(int)> bytes [number of dicom tags] = 0..<number of records>
// <sizeof(int)> bytes [number of aux fields] = 0..<number of records>
// <sizeof(int)> bytes [reserved field]
// first dicom tag, all tags are sorted by unsigned integer value
// [
//	<sizeof(int)> bytes [flag]
//	<sizeof(int)> bytes [name]
//	(sizeof(void *) bytes) [item value offset] | [ptr to subitem object] depends on item flags
//	<sizeof(int)> bytes [item length]
//	<sizeof(int)> bytes [offset in original dicom file]
// ]
// ...
// first aux field, all aux fields are sorted by char name
// [
//	<sizeof(int)> bytes [flag]
//	<sizeof(int)> bytes [name offset]
//	<sizeof(int)> bytes [name length]
//	(sizeof(void *) bytes) [item value offset] | [ptr to subitem object] depends on item flags
//	<sizeof(int)> bytes [item length]
//	<sizeof(int)> bytes [offset in original dicom file]
// ]
// ...
// <variable length> buffer of values
// }

// next tree item
// {
// ...
// }

// ...

// forward declarations
class DcmObject;
class DcmSequenceOfItems;
class DcmDataset;
class SomiLogger;

namespace somi
{

namespace dsi
{

class node;

struct tag_item
{
    uint32_t flags;
    uint32_t name;
    uint32_t offset;
    uint32_t len;
    uint32_t multiplicy;

    node* subitem;
};

struct str_item
{
    uint32_t flags;
    uint32_t name_off;
    uint32_t name_len;
    uint32_t offset;
    uint32_t len;
    uint32_t multiplicy;

    node* subitem;
};

#define TAG_DISK_SIZE (offsetof(tag_item, multiplicy) + sizeof(uint32_t))
#define STR_DISK_SIZE (offsetof(str_item, multiplicy) + sizeof(uint32_t))

#define dsiStrIsSubitem(__item) (__item && ((__item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM) && __item->subitem)
#define dsiStrItem2Object(__item) \
    ((__item && (__item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM) ? __item->subitem : NULL)
#define dsiTagIsSubitem(__item) (__item && ((__item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM) && __item->subitem)
#define dsiTagItem2Object(__item) \
    ((__item && (__item->flags & DSI_VALID_SUBITEM) == DSI_VALID_SUBITEM) ? __item->subitem : NULL)

#define dsiTagItemVR(__item) (__item ? ((__item->flags >> DSI_FLAG_VR_START_BIT) & ((2 << DSI_FLAG_VR_NUM_BITS) - 1)) : 0)
#define dsiTagSetItemVR(flags, vr)                                                                  \
    ((flags & ~(((static_cast<uint32_t>(2) << DSI_FLAG_VR_NUM_BITS) - 1) << DSI_FLAG_VR_START_BIT)) \
        | ((static_cast<uint32_t>(vr) & ((static_cast<uint32_t>(2) << DSI_FLAG_VR_NUM_BITS) - 1)) << DSI_FLAG_VR_START_BIT))

class node
{
public:
    node();
    node(const node& that);
    node(node&& that);

    virtual ~node();

    void clear();
    void close();

    // capture control on the that data, that object will be empty after this call !!!
    const node& attach(const node& that);

    OFCondition read(const std::string& fileName, bool lock_file = false);
    virtual OFCondition read(FILE* file, bool lock_file = false);
    virtual OFCondition read(unsigned char* ptr, int len, bool need_free);

    bool create(unsigned int tag_buf_size = 2048, unsigned int str_buf_size = 2048, unsigned int val_buf_size = 2048);

#ifndef _DSI_NO_DCMTK_
    virtual OFCondition createFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter = nullptr);
    virtual OFCondition updateFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter = nullptr);
    virtual OFCondition addFromDataset(DcmItem* object, const std::function<bool(const DcmTag&)>& filter = nullptr);
    virtual OFCondition createFromSeq(DcmSequenceOfItems* seq, const std::function<bool(const DcmTag&)>& filter = nullptr);
    virtual OFCondition createFromDicom(const std::string& fileName,
        const E_FileReadMode readMode = ERM_autoDetect,
        const E_TransferSyntax xfer = EXS_Unknown,
        bool addMeta = false,
        const std::function<bool(const DcmTag&)>& filter = nullptr);
#endif

    virtual OFCondition write(const std::string& fileName, bool write_header = true, bool lock_file = false) const;
    virtual OFCondition write(FILE* file, bool write_header = true, bool lock_file = false) const;

    virtual bool find(std::string_view name, std::string& value, std::string_view def = std::string_view{}) const;
    virtual bool find(unsigned int name, std::string& value, std::string_view def = std::string_view{}) const;

    std::string findString(std::string_view name, std::string_view def = std::string_view{}) const;
    std::string findString(unsigned int name, std::string_view def = std::string_view{}) const;

    int findi(std::string_view name, int def = 0) const;
    bool findis(std::string_view name, int& value, int def = 0) const;

    int findi(unsigned int name, int def = 0) const;
    bool findis(unsigned int name, int& value, int def = 0) const;

    double findd(std::string_view name, double def = 0.0) const;
    double findd(unsigned int name, double def = 0.0) const;

    bool matches(bool case_sensitive, std::string_view name, std::string_view value) const;

    bool add(unsigned int name, std::string_view value, unsigned int multiplicy = 1, bool replace = true, int dsi_vr = 0);
    bool add(std::string_view name, std::string_view value, bool replace = true);

    bool add(unsigned int name, int value, bool replace = true, int dsi_vr = 0);
    bool add(std::string_view name, int value, bool replace = true);

    bool add(unsigned int name, double value, bool replace = true, int dsi_vr = 0);
    bool add(std::string_view name, double value, bool replace = true);

    bool add64(std::string_view name, int64_t value, bool replace = true);

    int64_t findi64(std::string_view name, int64_t def = 0) const;
    uint64_t findu64(std::string_view name, uint64_t def = 0) const;

    bool add64(unsigned int name, int64_t value, bool replace = true, int dsi_vr = 0);
    int64_t findi64(unsigned int name, int64_t def = 0) const;

    bool add(unsigned int name, const int* values, unsigned int multiplicy, bool replace = true, int dsi_vr = 0);
    bool add(unsigned int name, const double* values, unsigned int multiplicy, bool replace = true, int dsi_vr = 0);
    bool add(unsigned int name, const int64_t* values, unsigned int multiplicy, bool replace = true, int dsi_vr = 0);

    bool addb(unsigned int name, const void* value, unsigned int len, bool replace = true, int dsi_vr = 0);

    node* addSubItem(unsigned int name,
        bool createItem = true,
        bool replace = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

    node* addSubItem(std::string_view name,
        bool createItem = true,
        bool replace = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

#ifndef _DSI_NO_DCMTK_
    OFCondition addDcmElement(DcmElement& elem, const std::function<bool(const DcmTag&)>& filter = nullptr);
#endif

    // remove by name
    bool remove(unsigned int name);
    // remove by index
    bool remove_tag(unsigned int pos);
    // remove by name
    bool remove(std::string_view name);

    bool move(unsigned int src_name, unsigned int dst_name);
    bool move(std::string_view src_name, std::string_view dst_name);

#ifndef _DSI_NO_DCMTK_
    const char* checkPrivateReservationTag(const DcmTagKey& name);

    bool add(const DcmTagKey& name,
        std::string_view value,
        unsigned int multiplicy = 1,
        bool replace = true,
        DcmEVR evr = EVR_UNKNOWN);

    bool add(const DcmTagKey& name, int value, bool replace = true, DcmEVR evr = EVR_UNKNOWN);

    bool add(const DcmTagKey& name, double value, bool replace = true, DcmEVR evr = EVR_UNKNOWN);

    bool add64(const DcmTagKey& name, int64_t value, bool replace = true, DcmEVR evr = EVR_UNKNOWN);

    node* addSubItem(const DcmTagKey& name,
        bool createItem = true,
        bool replace = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

    std::string findString(const DcmTagKey& name, std::string_view def = std::string_view{}) const;

    tag_item* findTag(const DcmTagKey& name) const;

    bool remove(const DcmTagKey& name);
#endif

    inline unsigned int get_num_tags() const
    {
        return m_num_tags;
    }

    inline unsigned int get_num_strs() const
    {
        return m_num_strs;
    }

    tag_item* get_tag(unsigned int pos) const;
    str_item* get_str(unsigned int pos) const;

    tag_item* findTag(unsigned int name) const;
    str_item* findStr(std::string_view name) const;

    node* findSubTag(unsigned int name) const;
    node* findSubStr(std::string_view name) const;

#ifndef _DSI_NO_DCMTK_
    DcmEVR get_tag_evr(const tag_item* item) const;
#endif

    inline void* get_tag_binary(const tag_item* item) const
    {
        return item ? reinterpret_cast<void*>(m_values + item->offset) : NULL;
    }

    inline int get_tag_integer(const tag_item* item, unsigned int pos = 0, int def = 0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<int*>(m_values + item->offset))[pos];
    }

    inline int64_t get_tag_integer64(const tag_item* item, unsigned int pos = 0, int64_t def = 0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<int64_t*>(m_values + item->offset))[pos];
    }

    inline double get_tag_double(const tag_item* item, unsigned int pos = 0, double def = 0.0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + item->offset)))[pos];
    }

    inline std::string_view get_tag_string(const tag_item* item, std::string_view def = std::string_view{}) const
    {
        if (!item)
            return def;
        if (item->len == 0)
            return def;
        return std::string_view(reinterpret_cast<const char*>(m_values + item->offset), item->len);
    }

    inline void* get_str_binary(const str_item* item) const
    {
        return item ? reinterpret_cast<void*>(m_values + item->offset) : NULL;
    }

    inline int get_str_integer(const str_item* item, unsigned int pos = 0, int def = 0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<int*>(m_values + item->offset))[pos];
    }

    inline int64_t get_str_integer64(const str_item* item, unsigned int pos = 0, int64_t def = 0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<int64_t*>(m_values + item->offset))[pos];
    }

    inline double get_str_double(const str_item* item, unsigned int pos = 0, double def = 0.0) const
    {
        if (!item)
            return def;
        if (pos >= item->multiplicy)
            return def;
        if (item->len == 0)
            return def;
        return (reinterpret_cast<const double*>(reinterpret_cast<const void*>(m_values + item->offset)))[pos];
    }

    inline std::string_view get_str_string(const str_item* item, std::string_view def = std::string_view{}) const
    {
        if (!item)
            return def;
        if ((item->flags & DSI_FLAG_STRING) == 0)
            return def;
        if (item->len == 0)
            return def;
        return std::string_view(reinterpret_cast<const char*>(m_values + item->offset), item->len);
    }

    inline unsigned int get_str_string_len(const str_item* item) const
    {
        if (!item)
            return 0;
        if ((item->flags & DSI_FLAG_STRING) == 0)
            return 0;
        return item->len;
    }

    inline std::string_view get_str_name(const str_item* item) const
    {
        return item ? std::string_view(reinterpret_cast<const char*>(m_values + item->name_off), item->name_len)
                    : std::string_view{};
    }

    virtual bool getString(const tag_item* item, std::string& value, int pos = -1, char delim = '\\') const;
    virtual bool getStrings(
        const tag_item* item, std::vector<std::string>& values, char delim = '\\', bool trimSpaces = false) const;

    virtual bool getString(const str_item* item, std::string& value, int pos = -1, char delim = '\\') const;

    int64_t getInt64(const str_item* item, int64_t def = 0) const;
    int64_t getInt64(const tag_item* item, int64_t def = 0) const;

    // assign operator
    node& operator=(const node& value);

    // add operator
    node& operator+=(const node& value);

    void copy(const node& src, const node* ref, bool onlyTags, bool replace = true, bool cloneRefTree = false);

#ifndef _DSI_NO_DCMTK_
    std::string getPrivateCreator(const DcmTag& tag) const;
    OFCondition copyToDataset(DcmItem* dset, DcmItem* meta = NULL) const;
    OFCondition copyToDcmFile(DcmFileFormat* dfile) const;
#endif

    void dump(const std::function<void(std::string_view)>& logger, unsigned int level = 0) const;
    void dump(std::string& buffer, const std::function<void(std::string_view)>& logger, unsigned int level = 0) const;

    std::string toString(unsigned int level = 0) const;

#ifndef _DSI_NO_DCMTK_
    std::string toJSON(bool writeTags, bool writeStrs, const std::string& baseBulkURI, const node* ref = NULL) const;
#endif

    // writes UTF-8 encoded, dcmtk compatible xml file
    bool writeXML(const std::string& fileName, bool writeTags, bool writeStrs) const;
    bool writeXML(std::ostream& out, bool writeTags, bool writeStrs) const;

protected:
    // true if tags buffer is allocated
    bool m_free_tags;
    // number of tags
    unsigned int m_num_tags;
    // size of tags buf in bytes
    unsigned int m_tags_size;
    // ptr to tags array
    tag_item* m_tags;

    // true if str buffer is allocated
    bool m_free_strs;
    // number of strs fields
    unsigned int m_num_strs;
    // size of strs buf in bytes
    unsigned int m_strs_size;
    // ptr to strs array
    str_item* m_strs;

    // true if buffer of values is allocated
    bool m_free_values;
    // size of values buf in bytes
    unsigned int m_values_buf_size;
    unsigned int m_values_size;
    unsigned char* m_values;

    int fast_find(unsigned int name, bool findInsPos = false) const;
    int fast_find(std::string_view name, bool findInsPos = false, bool* gotit = nullptr) const;

    bool toBuffer(unsigned char** buf, unsigned int& size) const;
    unsigned int getItemSize() const;

private:
    bool want_add_tag();
    bool want_add_str();
    bool want_add_value(unsigned int size, unsigned int& offset);

    bool addTag(
        unsigned int name, uint32_t flag, const void* value, unsigned int value_len, unsigned int multiplicy, bool replace);

    bool addStr(std::string_view name, uint32_t flag, const void* value, unsigned int value_len, bool replace);

#ifndef _DSI_NO_DCMTK_
    std::string toJSONint(
        std::string tpath, bool writeTags, bool writeStrs, const std::string& baseBulkURI, const node* ref) const;
#endif

    bool m_is_attached;
};

#ifdef _DEBUG
void dsi_dump(node* dsi, unsigned int level = 0);
#endif

#ifndef _DSI_NO_DCMTK_
bool SlowTagsFilter(const DcmTag&);
#endif
}
}
#endif