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
#include <charconv>
#include <span>
#include <vector>
#include <concepts>
#include <type_traits>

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

#include <somi/utils/strutil.h>

/**
  DICOM Fast Indexed Tree
  IMPORTANT! DSI files are not compatible for LE<->BE platforms
  4 bytes [magic number] = 0xD51585EB
  4 bytes [DSI version] = 3

  first tree item (root)
  {
  4 bytes [item length] = 0..xxx
  4 bytes [number of dicom tags] = 0..<number of records>
  4 bytes [number of aux fields] = 0..<number of records>
  4 bytes [reserved field]
  first dicom tag, all tags are sorted by unsigned integer value
  [
    4 bytes [configuration]
    4 bytes [tag name]
    4 bytes [item value offset] | [ptr to container object] depends on item flags
    4 bytes [item length]
    4 bytes [value multiplicy]
  ]
  ...
  first aux field, all aux fields are sorted by char name
  [
    4 bytes [configuration]
    4 bytes [name offset]
    4 bytes [name length]
    4 bytes [item value offset] | [ptr to container object] depends on item flags
    4 bytes [item length]
    4 bytes [value multiplicy]
  ]
  ...
  <variable length> buffer of values
  }

  next tree item
  {
  ...
  }

**/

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

#define DSI_MAGIC 0xD51585EB
// version 3, added VR id to tag flag field
#define DSI_CURRENT_VERSION 3
#define DSI_MAX_RECORDS 500000

enum class item_type_t : uint8_t
{
    NONE = 0,
    SCALAR = 1,
    MAP = 2,
    ARRAY = 3
};

enum class data_type_t : uint8_t
{
    NONE = 0,
    STRING = 1,
    INTEGER = 2,
    DOUBLE = 3,
    BINARY = 4,
    INT64 = 5,
    UINT64 = 6
};

enum DsiEVR : uint8_t
{
    /// Internal type
    DSI_EVR_UNKNOWN = 0,

    /// application entity title
    DSI_EVR_AE = 1,

    /// age string
    DSI_EVR_AS = 2,

    /// attribute tag
    DSI_EVR_AT = 3,

    /// code string
    DSI_EVR_CS = 4,

    /// date string
    DSI_EVR_DA = 5,

    /// decimal string
    DSI_EVR_DS = 6,

    /// date time string
    DSI_EVR_DT = 7,

    /// float single-precision
    DSI_EVR_FL = 8,

    /// float double-precision
    DSI_EVR_FD = 9,

    /// integer string
    DSI_EVR_IS = 10,

    /// long string
    DSI_EVR_LO = 11,

    /// long text
    DSI_EVR_LT = 12,

    /// other byte string
    DSI_EVR_OB = 13,

    /// other double string
    DSI_EVR_OD = 14,

    /// other float string
    DSI_EVR_OF = 15,

    /// other word string
    DSI_EVR_OW = 16,

    /// person name
    DSI_EVR_PN = 17,

    /// short string
    DSI_EVR_SH = 18,

    /// signed long
    DSI_EVR_SL = 19,

    /// sequence of items
    DSI_EVR_SQ = 20,

    /// signed short
    DSI_EVR_SS = 21,

    /// short text
    DSI_EVR_ST = 22,

    /// time string
    DSI_EVR_TM = 23,

    /// unlimited characters
    DSI_EVR_UC = 24,

    /// unique identifier
    DSI_EVR_UI = 25,

    /// unsigned long
    DSI_EVR_UL = 26,

    /// universal resource identifier or universal resource locator (URI/URL)
    DSI_EVR_UR = 27,

    /// unsigned short
    DSI_EVR_US = 28,

    /// unlimited text
    DSI_EVR_UT = 29,

    /// unknown value representation
    DSI_EVR_UN = 30,

    /// signed 64-bit very long
    DSI_EVR_SV = 31,

    /// unsigned 64-bit very long
    DSI_EVR_UV = 32,

    /// other 64-bit very long
    DSI_EVR_OV = 33,

    /// other long
    DSI_EVR_OL = 34,
};

#ifndef _DSI_NO_DCMTK_
DsiEVR DcmEVRToDsi(DcmEVR evr);
#endif

union tag_item_flags_t
{
    uint32_t raw = 0;
    struct
    {
        item_type_t item_type : 4;  // тип элемента
        data_type_t data_type : 4;  // тип данных
        DsiEVR vr : 6;              // DICOM VR
        uint32_t reserved : 17;     // резервированные биты
        bool mark : 1;              // отметка
    } bits;

    tag_item_flags_t() = default;

    explicit tag_item_flags_t(uint32_t config) : raw(config)
    {
    }

    tag_item_flags_t(data_type_t dt)
    : bits{ .item_type = item_type_t::SCALAR, .data_type = dt, .vr = DSI_EVR_UNKNOWN, .reserved = 0, .mark = false }
    {
    }

    tag_item_flags_t(data_type_t dt, DsiEVR evr)
    : bits{ .item_type = item_type_t::SCALAR, .data_type = dt, .vr = evr, .reserved = 0, .mark = false }
    {
    }

    tag_item_flags_t(item_type_t it, data_type_t dt, DsiEVR evr)
    : bits{ .item_type = it, .data_type = dt, .vr = evr, .reserved = 0, .mark = false }
    {
    }
};

struct tag_item
{
    tag_item_flags_t config;
    uint32_t name;
    uint32_t offset;
    uint32_t len;
    uint32_t multiplicy;

    node* container;

    tag_item() : config(), name(0), offset(0), len(0), multiplicy(0), container(nullptr)
    {
    }
};

union str_item_flags_t
{
    uint32_t raw = 0;
    struct
    {
        item_type_t item_type : 4;  // тип элемента
        data_type_t data_type : 4;  // тип данных
        uint32_t reserved : 23;     // резервированные биты
        bool mark : 1;              // отметка
    } bits;

    str_item_flags_t() = default;

    explicit str_item_flags_t(uint32_t config) : raw(config)
    {
    }

    str_item_flags_t(data_type_t dt) : bits{ .item_type = item_type_t::SCALAR, .data_type = dt, .reserved = 0, .mark = false }
    {
    }

    str_item_flags_t(item_type_t it, data_type_t dt) : bits{ .item_type = it, .data_type = dt, .reserved = 0, .mark = false }
    {
    }
};

struct str_item
{
    str_item_flags_t config;
    uint32_t name_off;
    uint32_t name_len;
    uint32_t offset;
    uint32_t len;
    uint32_t multiplicy;

    node* container;

    str_item() : config(), name_off(0), name_len(0), offset(0), len(0), multiplicy(0), container(nullptr)
    {
    }
};

template<typename T>
constexpr bool isScalar(const T& t) noexcept
{
    if constexpr (std::is_pointer_v<T>)
    {
        return t != nullptr && t->config.bits.item_type == item_type_t::SCALAR;
    }
    else
    {
        return t.config.bits.item_type == item_type_t::SCALAR;
    }
}

template<typename T>
constexpr void isScalar(T& t, bool flag) noexcept
{
    t.config.bits.item_type = item_type_t::SCALAR;
}

template<typename T>
constexpr bool isMap(const T& t) noexcept
{
    if constexpr (std::is_pointer_v<T>)
    {
        return t != nullptr && t->config.bits.item_type == item_type_t::MAP;
    }
    else
    {
        return t.config.bits.item_type == item_type_t::MAP;
    }
}

template<typename T>
constexpr void isMap(T& t, bool flag) noexcept
{
    t.config.bits.item_type = item_type_t::MAP;
}

template<typename T>
constexpr bool isArray(const T& t) noexcept
{
    if constexpr (std::is_pointer_v<T>)
    {
        return t != nullptr && t->config.bits.item_type == item_type_t::ARRAY;
    }
    else
    {
        return t.config.bits.item_type == item_type_t::ARRAY;
    }
}

template<typename T>
constexpr void isArray(T& t, bool flag) noexcept
{
    t.config.bits.item_type = item_type_t::ARRAY;
}

template<typename T>
constexpr bool hasContainer(const T& t) noexcept
{
    if constexpr (std::is_pointer_v<T>)
    {
        return t != nullptr && (t->config.bits.item_type == item_type_t::ARRAY || t->config.bits.item_type == item_type_t::MAP)
            && t->container != nullptr;
    }
    else
    {
        return (t.config.bits.item_type == item_type_t::ARRAY || t.config.bits.item_type == item_type_t::MAP)
            && t.container != nullptr;
    }
}

template<typename T>
constexpr somi::dsi::node* itemToNode(const T& t) noexcept
{
    if constexpr (std::is_pointer_v<T>)
    {
        return ((t != nullptr)
                   && (t->config.bits.item_type == item_type_t::ARRAY || t->config.bits.item_type == item_type_t::MAP))
            ? t->container
            : nullptr;
    }
    else
    {
        return (t.config.bits.item_type == item_type_t::ARRAY || t.config.bits.item_type == item_type_t::MAP) ? t.container
                                                                                                              : nullptr;
    }
}

#define DSI_DATA_TYPE(item__) (item__ ? item__->config.bits.data_type : somi::dsi::data_type_t::NONE)
#define DSI_ITEM_TYPE(item__) (item__ ? item__->config.bits.item_type : somi::dsi::item_type_t::NONE)

#define TAG_DISK_SIZE (offsetof(tag_item, multiplicy) + sizeof(uint32_t))
#define STR_DISK_SIZE (offsetof(str_item, multiplicy) + sizeof(uint32_t))

class node
{
public:
    node() noexcept : node(item_type_t::MAP)
    {
    }

    node(item_type_t item_type) noexcept;

    node(const node& that) noexcept;

    node(node&& that) noexcept;

    virtual ~node();

    void clear();
    void close();

    // capture control on the that data, that object will be empty after this call !!!
    const node& attach(const node& that);

    bool isMap() const
    {
        return m_type == item_type_t::MAP;
    }

    bool isArray() const
    {
        return m_type == item_type_t::ARRAY;
    }

    OFCondition read(const std::string& fileName, bool lock_file = false);
    virtual OFCondition read(FILE* file, bool lock_file = false);
    virtual OFCondition read(unsigned char* ptr, size_t len, bool need_free);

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

    bool add(unsigned int name, std::string_view value, unsigned int multiplicy = 1, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(std::string_view name, std::string_view value);

    bool add(unsigned int name, int value, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(std::string_view name, int value);

    bool add(unsigned int name, double value, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(std::string_view name, double value);

    bool add64(std::string_view name, int64_t value);
    bool add64(std::string_view name, uint64_t value);

    int64_t findi64(std::string_view name, int64_t def = 0) const;
    uint64_t findu64(std::string_view name, uint64_t def = 0) const;

    bool add64(unsigned int name, int64_t value, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add64(unsigned int name, uint64_t value, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);

    int64_t findi64(unsigned int name, int64_t def = 0) const;
    uint64_t findu64(unsigned int name, uint64_t def = 0) const;

    bool add(unsigned int name, const int* values, unsigned int multiplicy, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(unsigned int name, const double* values, unsigned int multiplicy, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(unsigned int name, const int64_t* values, unsigned int multiplicy, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);
    bool add(unsigned int name, const uint64_t* values, unsigned int multiplicy, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);

    bool addb(unsigned int name, const void* value, unsigned int len, DsiEVR dsi_vr = DSI_EVR_UNKNOWN);

    // установить новый элемент типа ARRAY
    // текущий контейнер MAP: замена ключа с ключем name
    // текущий контейнер типа ARRAY: замена элемента с индексом name < sizeof(ARRAY)
    node* setArray(
        unsigned int name, bool createItem = true, unsigned int tag_buf_size = 2048, unsigned int val_buf_size = 2048);

    // вставить новый элемент типа ARRAY
    // текущий контейнер MAP: замена ключа с ключем name
    // текущий контейнер типа ARRAY: вставка элемента перед индексом name < sizeof(ARRAY)
    //   или добавление в конец массива если name >= sizeof(ARRAY)
    node* insertArray(
        unsigned int name, bool createItem = true, unsigned int tag_buf_size = 2048, unsigned int val_buf_size = 2048);

    // установить новый элемент типа MAP
    // текущий контейнер MAP<int>: замена ключа с ключем name
    // текущий контейнер типа ARRAY: замена элемента с индексом name < sizeof(ARRAY)
    node* setMap(unsigned int name,
        bool createItem = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

    // вставить новый элемент типа ARRAY
    // текущий контейнер MAP<int>: замена ключа с ключем name
    // текущий контейнер типа ARRAY: вставка элемента перед индексом name < sizeof(ARRAY)
    //   или добавление в конец массива если name >= sizeof(ARRAY)
    node* insertMap(unsigned int name,
        bool createItem = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

    // установить новый элемент типа MAP в контейнере типа MAP<string>
    node* setMap(std::string_view name,
        bool createItem = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

#ifndef _DSI_NO_DCMTK_
    OFCondition addDcmElement(DcmElement& elem, const std::function<bool(const DcmTag&)>& filter = nullptr);
#endif

    // удаление ячейки значения элемента
    template<typename I>
    bool remove_value(I item, unsigned int pos);

    // remove element by name
    bool remove(unsigned int name);
    // remove element by name
    bool remove(std::string_view name);

    // remove element by index
    bool remove_tag(unsigned int pos);
    bool remove_tag(const std::list<unsigned int>& pos);

    bool move(unsigned int src_name, unsigned int dst_name);
    bool move(std::string_view src_name, std::string_view dst_name);

#ifndef _DSI_NO_DCMTK_
    const char* checkPrivateReservationTag(const DcmTagKey& name);

    bool add(const DcmTagKey& name, std::string_view value, unsigned int multiplicy = 1, DcmEVR evr = EVR_UNKNOWN);

    bool add(const DcmTagKey& name, int value, DcmEVR evr = EVR_UNKNOWN);

    bool add(const DcmTagKey& name, double value, DcmEVR evr = EVR_UNKNOWN);

    bool add64(const DcmTagKey& name, int64_t value, DcmEVR evr = EVR_UNKNOWN);
    bool add64(const DcmTagKey& name, uint64_t value, DcmEVR evr = EVR_UNKNOWN);

    node* setMap(const DcmTagKey& name,
        bool createItem = true,
        unsigned int tag_buf_size = 2048,
        unsigned int str_buf_size = 2048,
        unsigned int val_buf_size = 2048);

    node* insertMap(const DcmTagKey& name,
        bool createItem = true,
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

    template<typename I>
    unsigned int get_vm(const I* item) const
    {
        return item ? item->multiplicy : 0;
    }

    template<typename I>
    inline std::span<std::byte> get_binary(const I* item) const
    {
        return { reinterpret_cast<std::byte*>(m_values + item->offset), item->len };
    }

    template<typename I>
    std::string_view get_string(const I item, std::string_view def = std::string_view{}) const;

    template<typename I>
    bool set_string(I item, std::string_view value, unsigned int vm);

    template<typename T, typename I>
    T get_value(const I item, const unsigned int pos = 0, const T& def = 0) const;

    template<typename T, typename I>
    bool set_value(I item, const unsigned int pos, const T& value);

    template<typename T, typename I>
    bool insert_value(I item, const unsigned int pos, const T& value);

    inline std::string_view get_str_name(const str_item* item) const
    {
        return item ? std::string_view(reinterpret_cast<const char*>(m_values + item->name_off), item->name_len)
                    : std::string_view{};
    }

    virtual bool getString(const tag_item* item, std::string& value, int pos = -1) const;
    virtual bool getStrings(const tag_item* item, std::vector<std::string>& values, bool trimSpaces = false) const;
    // работает только для элементов со значениями строкового типа
    virtual bool getStringsv(const tag_item* item, std::vector<std::string_view>& values) const;

    virtual bool getString(const str_item* item, std::string& value, int pos = -1) const;

    // assign operator
    node& operator=(const node& value) noexcept;

    // add operator
    node& operator+=(const node& value) noexcept;

    void copy(const node& src, const node* ref, bool onlyTags, bool cloneRefTree = false);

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

    bool toBuffer(unsigned char*& buf, unsigned int& size) const;
    unsigned int getItemSize() const;

private:
    bool want_add_tag();
    bool want_add_str();
    bool want_add_value(unsigned int size, unsigned int& offset);

    bool addTag(unsigned int name, tag_item_flags_t config, const void* value, unsigned int value_len, unsigned int multiplicy);

    bool addStr(std::string_view name, str_item_flags_t config, const void* value, unsigned int value_len);

#ifndef _DSI_NO_DCMTK_
    std::string toJSONint(
        std::string tpath, bool writeTags, bool writeStrs, const std::string& baseBulkURI, const node* ref) const;
#endif

    item_type_t m_type;
    bool m_is_attached;
};

template<typename I>
std::string_view node::get_string(const I item, std::string_view def) const
{
    if (DSI_DATA_TYPE(item) != somi::dsi::data_type_t::STRING)
        return def;
    return std::string_view(reinterpret_cast<const char*>(m_values + item->offset), item->len);
}

template<typename I>
bool node::set_string(I item, std::string_view value, unsigned int vm)
{
    if (DSI_DATA_TYPE(item) != somi::dsi::data_type_t::STRING)
        return false;

    unsigned int req_size = static_cast<unsigned int>(value.size());
    // хватает уже распределённого буфера ?
    if (item->len >= req_size)
    {
        // да, можно установить значение без выделения памяти
        memcpy(m_values + item->offset, value.data(), req_size);
        item->len = req_size;
        item->multiplicy = vm;
        return true;
    }

    // вычисляем размер памяти необходимый чтобы установить значение в позицию
    unsigned int offset;

    // запрашиваем
    if (!want_add_value(req_size, offset))
        return false;

    m_values_size += req_size;

    // копируем предыдущие данные
    item->offset = offset;
    item->len = req_size;
    item->multiplicy = vm;
    memcpy(m_values + item->offset, value.data(), req_size);
    return true;
}

template<typename T, typename I>
T node::get_value(const I item, const unsigned int pos, const T& def) const
{
    if constexpr (std::is_same_v<I, unsigned int>)
    {
        // ищем элемент
        const tag_item* item_ = findTag(item);
        if (!item_)
            return def;

        return get_value(item_, pos, def);
    }

    if (!item || !item->len)
        return def;

    switch (DSI_DATA_TYPE(item))
    {
        case somi::dsi::data_type_t::STRING:
        {
            T value;
            std::string_view sv(reinterpret_cast<const char*>(m_values + item->offset), item->len);
            auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
            if (ec != std::errc())
                return def;
            return value;
        }
        case somi::dsi::data_type_t::INTEGER:
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return def;
            return static_cast<T>((reinterpret_cast<const int*>(m_values + item->offset))[pos]);
        case somi::dsi::data_type_t::INT64:
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return def;
            return static_cast<T>((reinterpret_cast<const int64_t*>(m_values + item->offset))[pos]);
        case somi::dsi::data_type_t::UINT64:
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return def;
            return static_cast<T>((reinterpret_cast<const uint64_t*>(m_values + item->offset))[pos]);
        case somi::dsi::data_type_t::DOUBLE:
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return def;
            return static_cast<T>((reinterpret_cast<const double*>(m_values + item->offset))[pos]);
        default:
            return def;
    }
}

template<typename T, typename I>
bool node::set_value(I item, const unsigned int pos, const T& value)
{
    if (m_is_attached)
        return false;

    if constexpr (std::is_same_v<I, unsigned int>)
    {
        // ищем элемент
        tag_item* item_ = findTag(item);
        if (!item_)
            return false;

        return set_value(item_, pos, value);
    }

    // установка возможна в пределах 0..vm-1
    if (pos >= item->multiplicy)
        return false;

    switch (DSI_DATA_TYPE(item))
    {
        case somi::dsi::data_type_t::STRING:
        {
            std::vector<std::string_view> v;
            if (!getStringsv(item, v))
                return false;
            if (pos >= v.size())
                return false;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                v[pos] = value;
                return set_string(item, somi::strutil::join("\\", v), static_cast<unsigned int>(v.size()));
            }
            else
            {
                std::string value_ = std::to_string(value);
                v[pos] = value_;
                return set_string(item, somi::strutil::join("\\", v), static_cast<unsigned int>(v.size()));
            }
        }
        break;
        case somi::dsi::data_type_t::INTEGER:
        {
            using D = int;
            D* next = reinterpret_cast<D*>(m_values + item->offset);
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), next[pos]);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                next[pos] = static_cast<D>(value);
            }
        }
        break;
        case somi::dsi::data_type_t::INT64:
        {
            using D = int64_t;
            D* next = reinterpret_cast<D*>(m_values + item->offset);
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), next[pos]);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                next[pos] = static_cast<D>(value);
            }
        }
        break;
        case somi::dsi::data_type_t::UINT64:
        {
            using D = uint64_t;
            D* next = reinterpret_cast<D*>(m_values + item->offset);
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), next[pos]);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                next[pos] = static_cast<D>(value);
            }
        }
        break;
        case somi::dsi::data_type_t::DOUBLE:
        {
            using D = double;
            D* next = reinterpret_cast<D*>(m_values + item->offset);
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), next[pos]);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                next[pos] = static_cast<D>(value);
            }
        }
        break;
        default:
            return false;
    }
    return true;
}

template<typename T, typename I>
bool node::insert_value(I item, const unsigned int pos, const T& value)
{
    if (m_is_attached)
        return false;

    if constexpr (std::is_same_v<I, unsigned int>)
    {
        // ищем элемент
        tag_item* item_ = findTag(item);
        if (!item_)
            return false;

        return insert_value(item_, pos, value);
    }

    // вставка возможно в пределах 0..vm
    if (pos > item->multiplicy)
        return false;

    unsigned int req_size;
    unsigned int offset;

    switch (DSI_DATA_TYPE(item))
    {
        case somi::dsi::data_type_t::STRING:
        {
            std::vector<std::string_view> v;
            if (!getStringsv(item, v))
                return false;
            if (pos > v.size())
                return false;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                v.insert(v.begin() + pos, value);
                return set_string(item, somi::strutil::join("\\", v), static_cast<unsigned int>(v.size()));
            }
            else
            {
                std::string value_ = std::to_string(value);
                v.insert(v.begin() + pos, value_);
                return set_string(item, somi::strutil::join("\\", v), static_cast<unsigned int>(v.size()));
            }
        }
        break;
        case somi::dsi::data_type_t::INTEGER:
        {
            using D = int;

            D value_;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), value_);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                value_ = static_cast<D>(value);
            }

            // вычисляем размер памяти необходимый чтобы установить значение в позицию
            req_size = (item->multiplicy + 1) * sizeof(D);
            // запрашиваем
            if (!want_add_value(req_size, offset))
                return false;
            m_values_size += req_size;
            // копируем данные
            const D* prev = reinterpret_cast<const D*>(m_values + item->offset);
            D* next = reinterpret_cast<D*>(m_values + offset);
            for (unsigned int i = 0; i < pos; ++i)
            {
                *(next++) = *(prev++);
            }
            *(next++) = value_;
            for (unsigned int i = pos + 1; i < item->multiplicy; ++i)
            {
                *(next++) = *(prev++);
            }
        }
        break;
        case somi::dsi::data_type_t::INT64:
        {
            using D = int64_t;

            D value_;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), value_);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                value_ = static_cast<D>(value);
            }
            // вычисляем размер памяти необходимый чтобы установить значение в позицию
            req_size = (item->multiplicy + 1) * sizeof(D);
            // запрашиваем
            if (!want_add_value(req_size, offset))
                return false;
            m_values_size += req_size;
            // копируем данные
            const D* prev = reinterpret_cast<const D*>(m_values + item->offset);
            D* next = reinterpret_cast<D*>(m_values + offset);
            for (unsigned int i = 0; i < pos; ++i)
            {
                *(next++) = *(prev++);
            }
            *(next++) = value_;
            for (unsigned int i = pos + 1; i < item->multiplicy; ++i)
            {
                *(next++) = *(prev++);
            }
        }
        break;
        case somi::dsi::data_type_t::UINT64:
        {
            using D = uint64_t;

            D value_;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), value_);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                value_ = static_cast<D>(value);
            }
            // вычисляем размер памяти необходимый чтобы установить значение в позицию
            req_size = (item->multiplicy + 1) * sizeof(D);
            // запрашиваем
            if (!want_add_value(req_size, offset))
                return false;
            m_values_size += req_size;
            // копируем данные
            const D* prev = reinterpret_cast<const D*>(m_values + item->offset);
            D* next = reinterpret_cast<D*>(m_values + offset);
            for (unsigned int i = 0; i < pos; ++i)
            {
                *(next++) = *(prev++);
            }
            *(next++) = value_;
            for (unsigned int i = pos + 1; i < item->multiplicy; ++i)
            {
                *(next++) = *(prev++);
            }
        }
        break;
        case somi::dsi::data_type_t::DOUBLE:
        {
            using D = double;

            D value_;
            if constexpr (std::is_convertible_v<std::decay_t<T>, std::string_view>)
            {
                auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), value_);
                if (ec != std::errc())
                    return false;
            }
            else
            {
                value_ = static_cast<D>(value);
            }
            // вычисляем размер памяти необходимый чтобы установить значение в позицию
            req_size = (item->multiplicy + 1) * sizeof(D);
            // запрашиваем
            if (!want_add_value(req_size, offset))
                return false;
            m_values_size += req_size;
            // копируем данные
            const D* prev = reinterpret_cast<const D*>(m_values + item->offset);
            D* next = reinterpret_cast<D*>(m_values + offset);
            for (unsigned int i = 0; i < pos; ++i)
            {
                *(next++) = *(prev++);
            }
            *(next++) = value_;
            for (unsigned int i = pos + 1; i < item->multiplicy; ++i)
            {
                *(next++) = *(prev++);
            }
        }
        break;
        default:
            return false;
    }
    item->offset = offset;
    item->len = req_size;
    item->multiplicy++;
    return true;
}

template<typename I>
bool node::remove_value(I item, unsigned int pos)
{
    if (!item || m_is_attached)
        return false;

    if constexpr (std::is_same_v<I, unsigned int>)
    {
        // ищем элемент
        tag_item* item_ = findTag(item);
        if (!item_)
            return false;

        return remove_value(item_, pos);
    }

    switch (DSI_DATA_TYPE(item))
    {
        case somi::dsi::data_type_t::STRING:
        {
            std::vector<std::string_view> v;
            if (!getStringsv(item, v))
                return false;
            if (pos >= v.size())
                return false;
            v.erase(v.begin() + pos);
            return set_string(item, somi::strutil::join("\\", v), static_cast<unsigned int>(v.size()));
        }
        case somi::dsi::data_type_t::INTEGER:
        {
            using T = int;
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return false;
            size_t elements_to_move = item->multiplicy - pos - 1;
            if (elements_to_move > 0)
            {
                std::memmove(&((reinterpret_cast<T*>(m_values + item->offset))[pos]),
                    &((reinterpret_cast<T*>(m_values + item->offset))[pos + 1]),
                    elements_to_move * sizeof(T));
            }
            item->len -= static_cast<unsigned int>(sizeof(T));
            item->multiplicy -= 1;
        }
        break;
        case somi::dsi::data_type_t::INT64:
        {
            using T = int64_t;
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return false;
            size_t elements_to_move = item->multiplicy - pos - 1;
            if (elements_to_move > 0)
            {
                std::memmove(&((reinterpret_cast<T*>(m_values + item->offset))[pos]),
                    &((reinterpret_cast<T*>(m_values + item->offset))[pos + 1]),
                    elements_to_move * sizeof(T));
            }
            item->len -= static_cast<unsigned int>(sizeof(T));
            item->multiplicy -= 1;
        }
        break;
        case somi::dsi::data_type_t::UINT64:
        {
            using T = uint64_t;
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return false;
            size_t elements_to_move = item->multiplicy - pos - 1;
            if (elements_to_move > 0)
            {
                std::memmove(&((reinterpret_cast<T*>(m_values + item->offset))[pos]),
                    &((reinterpret_cast<T*>(m_values + item->offset))[pos + 1]),
                    elements_to_move * sizeof(T));
            }
            item->len -= static_cast<unsigned int>(sizeof(T));
            item->multiplicy -= 1;
        }
        break;
        case somi::dsi::data_type_t::DOUBLE:
        {
            using T = double;
            if (pos >= item->multiplicy || item->len < ((pos + 1) * sizeof(T)))
                return false;
            size_t elements_to_move = item->multiplicy - pos - 1;
            if (elements_to_move > 0)
            {
                std::memmove(&((reinterpret_cast<T*>(m_values + item->offset))[pos]),
                    &((reinterpret_cast<T*>(m_values + item->offset))[pos + 1]),
                    elements_to_move * sizeof(T));
            }
            item->len -= static_cast<unsigned int>(sizeof(T));
            item->multiplicy -= 1;
        }
        break;
        default:
            return false;
    }
    return true;
}

#ifdef _DEBUG
void dsi_dump(node* dsi, unsigned int level = 0);
#endif

#ifndef _DSI_NO_DCMTK_
bool SlowTagsFilter(const DcmTag&);
#endif
}
}
#endif