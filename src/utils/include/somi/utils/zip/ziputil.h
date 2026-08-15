#ifndef NSSOMI_ZIPUTIL_H
#define NSSOMI_ZIPUTIL_H

#include <stdint.h>
#include <time.h>
#include <vector>
#include <string>
#include <algorithm>

// https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT

#define CENTRAL_MAGIC "PK\1\2"
#define CENTRAL_MAGIC_UINT 0x02014b50u
#define LOCAL_MAGIC "PK\3\4"
#define EOCD_MAGIC "PK\5\6"
#define EOCD_MAGIC_UINT 0x06054b50u
#define DATADES_MAGIC "PK\7\10"
#define EOCD64LOC_MAGIC "PK\6\7"
#define EOCD64LOC_MAGIC_UINT 0x07064b50u
#define EOCD64_MAGIC "PK\6\6"
#define EOCD64_MAGIC_UINT 0x06064b50u
#define CDENTRYSIZE 46u
#define CD64ENTRYSIZE 78u
#define CD64EXTRALEN 28u
#define LENTRYSIZE 30
#define MAXCOMLEN 65536
#define MAXEXTLEN 65536
#define EOCDLEN 22
#define EOCD64LOCLEN 20
#define EOCD64LEN 56
#define CDBUFSIZE (MAXCOMLEN + EOCDLEN + EOCD64LOCLEN)
#define BUFSIZE 8192
#define EFZIP64SIZE 28
#define EF_WINZIP_AES_SIZE 7
#define MAX_DATA_DESCRIPTOR_LENGTH 24

#define ZIP_OPSYS_UNIX 0x03u
#define ZIP_OPSYS_DEFAULT ZIP_OPSYS_UNIX

#define ZIP_CM_DEFAULT -1 /* better of deflate or store */
#define ZIP_CM_DEFLATE 8  /* deflated */

#define ZIP_EM_NONE 0 /* not encrypted */

/* according to unzip-6.0's zipinfo.c, this corresponds to a regular file with rw permissions for everyone */
// #define ZIP_EXT_ATTRIB_DEFAULT (0100666u << 16)
#define ZIP_EXT_ATTRIB_DEFAULT (0640u << 16)
/* according to unzip-6.0's zipinfo.c, this corresponds to a directory with rwx permissions for everyone */
// #define ZIP_EXT_ATTRIB_DEFAULT_DIR (0040777u << 16)
#define ZIP_EXT_ATTRIB_DEFAULT_DIR (0755u << 16)

/* directory entry: general purpose bit flags */

#define ZIP_GPBF_ENCRYPTED 0x0001u         /* is encrypted */
#define ZIP_GPBF_DATA_DESCRIPTOR 0x0008u   /* crc/size after file data */
#define ZIP_GPBF_STRONG_ENCRYPTION 0x0040u /* uses strong encryption */
#define ZIP_GPBF_ENCODING_UTF_8 0x0800u    /* file name encoding is UTF-8 */

static void _zip_put(std::vector<uint8_t>& v, const std::string& s)
{
    std::transform(s.cbegin(),
        s.cend(),
        std::back_inserter(v),
        [](const auto& c)
        {
            return static_cast<uint8_t>(c);
        });
}

static void _zip_put(std::vector<uint8_t>& v, const char* s, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        v.push_back(static_cast<uint8_t>(s[i]));
    }
}

[[maybe_unused]] static void _zip_put_8(std::vector<uint8_t>& v, uint8_t i)
{
    v.push_back(i);
}

static void _zip_put_16(std::vector<uint8_t>& v, uint16_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
}

static void _zip_put_32(std::vector<uint8_t>& v, uint32_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 16) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 24) & 0xff));
}

static void _zip_put_64(std::vector<uint8_t>& v, uint64_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 16) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 24) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 32) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 40) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 48) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 56) & 0xff));
}

static void _zip_u2d_time(time_t intime, uint16_t& dtime, uint16_t& ddate)
{
    struct tm* tpm;

    struct tm tm;
#ifdef _MSC_VER
    localtime_s(&tm, &intime);
    tpm = &tm;
#else
    tpm = localtime_r(&intime, &tm);
#endif

    if (tpm == NULL)
    {
        /* if localtime() fails, return an arbitrary date (1980-01-01 00:00:00) */
        ddate = (1 << 5) + 1;
        dtime = 0;
        return;
    }
    if (tpm->tm_year < 80)
    {
        tpm->tm_year = 80;
    }

    ddate = static_cast<uint16_t>(((tpm->tm_year + 1900 - 1980) << 9) + ((tpm->tm_mon + 1) << 5) + tpm->tm_mday);
    dtime = static_cast<uint16_t>(((tpm->tm_hour) << 11) + ((tpm->tm_min) << 5) + ((tpm->tm_sec) >> 1));

    return;
}

struct _zip_dirent
{
    uint16_t comp_method;
    uint32_t crc;
    uint64_t comp_size;
    uint64_t uncomp_size;
    std::string filename;
    int64_t offset;
    uint16_t file_time;
    uint16_t file_date;
};

static uint16_t _zip_get_16(std::vector<uint8_t>::iterator& it)
{
    uint16_t r = *it++;
    r |= static_cast<uint16_t>(*it++) << 8;
    return r;
}

static uint32_t _zip_get_32(std::vector<uint8_t>::iterator& it)
{
    uint32_t r = *it++;
    r |= static_cast<uint32_t>(*it++) << 8;
    r |= static_cast<uint32_t>(*it++) << 16;
    r |= static_cast<uint32_t>(*it++) << 24;
    return r;
}

static uint64_t _zip_get_64(std::vector<uint8_t>::iterator& it)
{
    uint64_t r = *it++;
    r |= static_cast<uint64_t>(*it++) << 8;
    r |= static_cast<uint64_t>(*it++) << 16;
    r |= static_cast<uint64_t>(*it++) << 24;
    r |= static_cast<uint64_t>(*it++) << 32;
    r |= static_cast<uint64_t>(*it++) << 40;
    r |= static_cast<uint64_t>(*it++) << 48;
    r |= static_cast<uint64_t>(*it++) << 56;
    return r;
}

#define INPUT_FILE_CHUNK_SIZE 16384

#endif