/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: documents/registry.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: the documents repository giving access to meta and content data
 *
 */

#include <somi/documents/registry.h>
#include <somi/documents/urn.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/documents/meta.h>
#include <somi/documents/storage.h>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>

namespace somi
{

namespace document
{
class Document;

std::string Registry::makeDocumentURN(std::string_view base_urn, std::string_view id) const
{
    if (base_urn.length() == 0)
        base_urn = somi::document::URN::Document;

    if (base_urn.back() != ':')
        return std::string(base_urn) + ':' + encodeDocumentIdentifier(id);

    return std::string(base_urn) + encodeDocumentIdentifier(id);
}

OFCondition Registry::getDocumentStream(Storage& storage, std::string urn, std::unique_ptr<std::istream>& out)
{
    Meta meta;

    OFCondition cond = storage.getDocumentMeta(urn, meta);

    if (cond.bad())
        return cond;

    return getDocumentStream(storage, meta, out);
}

OFCondition Registry::getDocumentStream(Storage& storage, const Meta& meta, std::unique_ptr<std::istream>& out)
{
    return storage.getDocumentStream(meta.urn(), out);
}

OFCondition Registry::getDocument(Storage& storage, std::string urn, std::shared_ptr<const Document>& document)
{
    Meta meta;

    OFCondition cond = storage.getDocumentMeta(urn, meta);

    if (cond.bad())
        return cond;

    return getDocument(storage, meta, document);
}

OFCondition Registry::getDocument(Storage& storage, const Meta& meta, std::shared_ptr<const Document>& document)
{
    return storage.getDocument(meta.urn(), document);
}

OFCondition Registry::putDocument(Storage& storage, Meta& meta, std::shared_ptr<const Document> doc)
{
    return storage.putDocument(meta, doc);
}

OFCondition Registry::updateDocument(Storage& storage, Meta& meta, std::shared_ptr<const Document> doc)
{
    return storage.updateDocument(meta, doc);
}

OFCondition Registry::removeDocument(Storage& storage, const std::string& urn)
{
    Meta meta;
    OFCondition cond = storage.getDocumentMeta(urn, meta);
    if (cond.bad())
        return cond;
    return storage.removeDocument(meta);
}

static bool urn_character_is_safe_(char c)
{
    // do not change this set!
    // A-Za-z0-9-._~

    return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_'
        || c == '~');
}

std::string Registry::encodeDocumentIdentifier(std::string_view id) const
{
    auto pos = std::string_view::npos;

    // find first unsafe char
    for (std::string_view::size_type i = 0; i < id.length(); i++)
    {
        if (!urn_character_is_safe_(id[i]))
        {
            pos = i;
            break;
        }
    }

    // the best solution for everyone
    if (pos == std::string_view::npos)
        return std::string(id);

    std::string s(id.substr(0, pos));

    s.reserve(s.length() + (id.length() - s.length()) * 3);

    static const char* hex = "0123456789ABCDEF";

    char c = id[pos];
    s += '%';
    s += hex[(c >> 4) & 0xf];
    s += hex[c & 0xf];

    for (std::string_view::size_type i = pos + 1; i < id.length(); i++)
    {
        c = id[i];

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

}
}