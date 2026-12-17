/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: documents/storage.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: the documents storage abstract class
 *
 */

#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/ofstd/ofstd.h>
#include <somi/documents/storage.h>
#include <somi/error.h>
#include <somi/net/address.h>
#include <somi/utils/fsutils.h>
#include <assert.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "error.h"

namespace somi
{

namespace document
{

static bool urn_character_is_safe_(char c)
{
    // do not change this set!
    // A-Za-z0-9-._~

    return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_'
        || c == '~');
}

static std::string _encodeDocumentIdentifier(std::string id)
{
    // find first unsafe char
    auto pos = std::find_if(id.cbegin(),
        id.cend(),
        [](const auto c)
        {
            return !urn_character_is_safe_(c);
        });

    // the best solution for everyone
    if (pos == id.end())
        return id;

    std::string s(id.cbegin(), pos);

    s.reserve(s.length() + (id.length() - s.length()) * 3);

    static const char* hex = "0123456789ABCDEF";

    char c = *pos;
    s += '%';
    s += hex[(c >> 4) & 0xf];
    s += hex[c & 0xf];
    ++pos;

    for (; pos != id.end(); ++pos)
    {
        c = *pos;
        if (urn_character_is_safe_(c))
        {
            s += c;
        }
        else
        {
            s += '%';
            s += hex[(c >> 4) & 0xf];
            s += hex[c & 0xf];
        }
    }

    return s;
}

static const std::string file_protocol_ = "file://";
static const std::string data_protocol_ = "data:";

std::string Storage::makeDocumentFileURL(std::string base_path, std::string id, std::string ext) const
{
    assert(base_path.length() > 0);

    if (base_path.back() != std::filesystem::path::preferred_separator)
        base_path += std::filesystem::path::preferred_separator;

    if (ext.front() != '.')
        ext = "." + ext;

    return file_protocol_ + base_path + _encodeDocumentIdentifier(id) + ext;
}

OFCondition Storage::getDocumentUrl(std::string urn, std::string& url)
{
    Meta meta;

    OFCondition cond = getDocumentMeta(urn, meta);

    if (cond.bad())
        return cond;

    url = meta.url();

    return EC_Normal;
}

OFCondition Storage::getDocumentMeta([[maybe_unused]] std::string urn, [[maybe_unused]] Meta& meta)
{
    // not implemented
    return EC_IllegalCall;
}

OFCondition Storage::getDocument(std::string urn, std::shared_ptr<const Document>& document)
{
    Meta meta;

    OFCondition cond = getDocumentMeta(urn, meta);

    if (cond.bad())
        return cond;

    return getDocument(meta, document);
}

OFCondition Storage::getDocument(const Meta& meta, std::shared_ptr<const Document>& document)
{
    std::unique_ptr<std::istream> stream;

    OFCondition cond = getDocumentStream(meta, stream);

    if (cond.bad())
        return cond;

    try
    {
        std::vector<unsigned char> d;

#ifdef _MSC_VER
        const unsigned int DOCUMENT_DATA_BLOCK_SIZE = 15000;
#else
        const unsigned int DOCUMENT_DATA_BLOCK_SIZE = 65536;
#endif  // _MSC_VER

        unsigned char buf[DOCUMENT_DATA_BLOCK_SIZE];

        while (!stream->eof())
        {
            stream->read(reinterpret_cast<char*>(buf), DOCUMENT_DATA_BLOCK_SIZE);

            auto gcount = stream->gcount();

            if (gcount > 0)
            {
                d.reserve(d.size() + static_cast<size_t>(gcount));

                d.insert(d.end(), buf, buf + gcount);
            }
        }

        document = std::make_shared<Document>(meta, std::make_shared<Data>(std::move(d)));
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidocs,
            EDocumentCond_ReadFailed,
            OF_error,
            ("Failed to read document " + meta.urn() + " : " + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition Storage::getDocumentStream(std::string urn, std::unique_ptr<std::istream>& out)
{
    Meta meta;

    OFCondition cond = getDocumentMeta(urn, meta);

    if (cond.bad())
        return cond;

    return getDocumentStream(meta, out);
}

OFCondition Storage::getDocumentStream(const Meta& meta, std::unique_ptr<std::istream>& out)
{
    std::string url = meta.url();

    // currently in this framework we support only local file system and embedded data:
    if (url.substr(0, file_protocol_.length()) == file_protocol_)
    {
        std::string filename = url.substr(file_protocol_.length());

        auto ptr = new std::fstream(filename, std::ios_base::binary | std::ios_base::in);
        out.reset(static_cast<std::istream*>(ptr));

        if (!ptr || !ptr->is_open())
        {
            return makeOFCondition(
                OFM_somidocs, EDocumentCond_UrlNotAccessible, OF_error, ("Failed to open file " + filename).c_str());
        }
    }
    else if (url.substr(0, data_protocol_.length()) == data_protocol_)
    {
        somi::net::DataAddress addr(url);

        if (!addr.mediaType().length())
        {
            return makeOFCondition(
                OFM_somidocs, EDocumentCond_WrongMIMEType, OF_error, "empty MIME type in RFC 2397 protocol URL");
        }

        if (addr.encoding() == "base64")
        {
            Uint8* data = NULL;

            const size_t length = OFStandard::decodeBase64(addr.data(), data);
            if (!length)
            {
                return makeOFCondition(OFM_somidocs, EDocumentCond_DecodeFailed, OF_error, "base64 bytestream is invalid");
            }

            out.reset(new std::istringstream(std::string(reinterpret_cast<const char*>(data), length)));
            delete[] data;
        }
        else
        {
            out.reset(new std::istringstream(addr.data()));
        }

        if (out == nullptr)
        {
            return makeOFCondition(OFM_somidocs, EDocumentCond_UrlNotAccessible, OF_error, "failed to create input stream");
        }
    }
    else
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_ReadFailed, OF_error, ("unsupported url " + url).c_str());
    }

    return EC_Normal;
}

OFCondition Storage::putDocument(Meta& meta, std::shared_ptr<const Document>& document)
{
    std::string url = meta.url();

    // currently in this framework we support only local file system:
    if (url.substr(0, file_protocol_.length()) == file_protocol_)
    {
        std::string filename = url.substr(file_protocol_.length());

        auto ptr = std::ofstream(filename);
        if (!ptr || !ptr.is_open())
        {
            return makeOFCondition(
                OFM_somidocs, EDocumentCond_UrlNotAccessible, OF_error, ("Failed to open file " + filename).c_str());
        }

        std::string data{ document->data()->data().begin(), document->data()->data().end() };
        ptr << data;
    }
    else
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_ReadFailed, OF_error, ("unsupported url " + url).c_str());
    }

    return EC_Normal;
}

OFCondition Storage::removeDocument(const Meta& meta)
{
    std::string url = meta.url();

    // currently in this framework we support only local file system:
    if (url.substr(0, file_protocol_.length()) == file_protocol_)
    {
        std::string filename = url.substr(file_protocol_.length());
        somi::fsutil::removeFileDir(filename);
    }
    else
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_ReadFailed, OF_error, ("unsupported url " + url).c_str());
    }

    return EC_Normal;
}

}
}