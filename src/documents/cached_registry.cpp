/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: documents/cached_registry.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: a fast kind of the document registry
 *
 */

#include <somi/documents/cached_registry.h>
#include <somi/utils/utils.h>
#include <somi/error.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <somi/documents/registry.h>
#include <somi/documents/storage.h>
#include <fstream>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "error.h"

namespace somi
{

namespace document
{

MemoryCachedRegistry::MemoryCachedRegistry(
    unsigned long long max_memory_used, unsigned int max_ttl, unsigned int validation_interval)
: m_cur_memory_used(0)
{
    m_max_memory_used = max_memory_used;
    m_max_ttl = max_ttl;
    m_validation_interval = validation_interval;
}

OFCondition MemoryCachedRegistry::getDocument(Storage& storage, const Meta& meta, std::shared_ptr<const Document>& document)
{
    std::unique_lock locker(m_mutex);

    CleanupDocumentCache();

    // very slow but fast to implement, okay for small document sets
    auto it = m_memory_cache.begin();
    for (; it != m_memory_cache.end(); it++)
    {
        if (meta.urn() == it->m_doc->meta().urn())
            break;
    }

    if (it != m_memory_cache.end())
    {
        // good news
        auto t_now = getUpTimeSeconds();

        if (it->m_last_update_time < (t_now - m_validation_interval))
        {
            // revalidate cache entry and reload document if it changed

            Meta meta2;

            OFCondition cond = storage.getDocumentMeta(meta.urn(), meta2);

            if (cond.good())
            {
                if (meta2.updated() != it->m_doc->meta().updated())
                {
                    std::shared_ptr<const Document> new_doc;

                    cond = Registry::getDocument(storage, meta2, new_doc);

                    if (cond.bad())
                        return cond;

                    // replace cached entry
                    decMemoryUsedStat(it->m_doc->size());
                    addMemoryUsedStat(new_doc->size());
                    it->m_doc = new_doc;
                }
            }
            else
            {
                // remove document from cache ?
                return cond;

                // or return obsolete document but how to notify calleer ?
            }

            it->m_last_update_time = t_now;
        }

        // update cache entry access time and return data
        it->m_last_access_time = t_now;
        document = it->m_doc;

        // move entry to top
        if (it != m_memory_cache.begin())
        {
            // not sure how fast is it
            std::swap(*it, *m_memory_cache.begin());
        }
    }
    else
    {
        // std::shared_ptr<const std::vector<unsigned char>> ext_data;

        OFCondition cond = Registry::getDocument(storage, meta, document);
        if (cond.bad())
            return cond;

        m_memory_cache.emplace_front(getUpTimeSeconds(), document);

        addMemoryUsedStat(m_memory_cache.front().size());
    }

    return EC_Normal;
}

// private memory stream
struct _membuf : std::streambuf
{
    _membuf(std::shared_ptr<const Data> data) : _data(data)
    {
        _begin = reinterpret_cast<char*>(const_cast<unsigned char*>(&_data->data().front()));
        _end = reinterpret_cast<char*>(const_cast<unsigned char*>(&_data->data().back()));

        this->setg(_begin, _begin, _end);
    }

    virtual pos_type seekoff(
        off_type off, std::ios_base::seekdir dir, [[maybe_unused]] std::ios_base::openmode which = std::ios_base::in) override
    {
        if (dir == std::ios_base::cur)
            gbump(static_cast<int>(off));
        else if (dir == std::ios_base::end)
            setg(_begin, _end + off, _end);
        else if (dir == std::ios_base::beg)
            setg(_begin, _begin + off, _end);

        return gptr() - eback();
    }

    virtual pos_type seekpos(std::streampos pos, std::ios_base::openmode mode) override
    {
        return seekoff(pos - pos_type(off_type(0)), std::ios_base::beg, mode);
    }

    std::shared_ptr<const Data> _data;
    char *_begin, *_end;
};

struct _imemstream : virtual _membuf, std::istream
{
    _imemstream(std::shared_ptr<const Data> data) : _membuf(data), std::istream(static_cast<std::streambuf*>(this))
    {
    }
};

OFCondition MemoryCachedRegistry::getDocumentStream(Storage& storage, const Meta& meta, std::unique_ptr<std::istream>& out)
{
    std::shared_ptr<const Document> document;

    OFCondition cond = getDocument(storage, meta, document);

    if (cond.bad())
        return cond;

    if (!document->size() || !document->data())
        return makeOFCondition(OFM_somidocs,
            EDocumentCond_UrlNotAccessible,
            OF_error,
            ("Failed to open data stream for " + document->meta().urn()).c_str());

    out.reset(new _imemstream(document->data()));
    if (out == nullptr)
        return EC_MemoryExhausted;

    return EC_Normal;
}

void MemoryCachedRegistry::CleanupDocumentCache()
{
    // TODO: gather statistics

    if (m_max_memory_used > 0)
    {
        while ((m_memory_cache.begin() != m_memory_cache.end()) && (m_cur_memory_used > m_max_memory_used))
        {
            decMemoryUsedStat(m_memory_cache.back().size());

            m_memory_cache.pop_back();
        }
    }

    if (m_max_ttl > 0)
    {
        auto t = getUpTimeSeconds();

        while ((m_memory_cache.begin() != m_memory_cache.end()) && ((t - m_memory_cache.back().m_last_access_time) > m_max_ttl))
        {
            auto doc_size = m_memory_cache.back().size();

            if (m_cur_memory_used > doc_size)
            {
                m_cur_memory_used -= doc_size;
            }
            else
            {
                // not possible but ...
                m_cur_memory_used = 0;
            }

            m_memory_cache.pop_back();
        }
    }
}

void MemoryCachedRegistry::addMemoryUsedStat(unsigned long long size)
{
    m_cur_memory_used += size;
}

void MemoryCachedRegistry::decMemoryUsedStat(unsigned long long size)
{
    if (m_cur_memory_used > size)
    {
        m_cur_memory_used -= size;
    }
    else
    {
        // not possible but ...
        m_cur_memory_used = 0;
    }
}

}
}