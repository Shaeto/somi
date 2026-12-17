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

#ifndef __DE_DOCUMENTS_CACHED_REGISTRY_H__
#define __DE_DOCUMENTS_CACHED_REGISTRY_H__

#include <somi/documents/registry.h>

#include <mutex>
#include <memory>
#include <list>
#include <istream>
#include <unordered_map>

namespace somi
{

namespace document
{

// the document registry using temporary memory cache
class MemoryCachedRegistry : public Registry
{
public:
    /** constructor
     * @param max_memory_used     - input, maximum allowed memory usage in bytes, 0 (zero) value sets unlimited usage
     * @param max_ttl             - input, remove document from cache if it was not accessed for >= max_ttl seconds, 0 (zero)
     * value sets unlimited TTL
     * @param validation_interval - input, interval in seconds how often to compare real document and cached record
     */
    MemoryCachedRegistry(unsigned long long max_memory_used, unsigned int max_ttl, unsigned int validation_interval);

    using somi::document::Registry::getDocument;

    /** get document data as an array of unsigned chars
     * @param storage - input, interface to the document storage
     * @param urn     - input, string, the document URN
     * @param out     - output, reference to smart pointer which will contain the document data
     * @return EC_Normal or error status
     */
    OFCondition getDocument(Storage& storage, const Meta& meta, std::shared_ptr<const Document>& document) override;

    using somi::document::Registry::getDocumentStream;

    /** get stream to access the document content
     * @param storage - input, interface to the document storage
     * @param meta    - input, the document meta
     * @param out     - output, stream for the document data
     * @return EC_Normal or error status
     */
    OFCondition getDocumentStream(Storage& storage, const Meta& meta, std::unique_ptr<std::istream>& out) override;

protected:
private:
    /// maximum allowed memory cache size in bytes
    unsigned long long m_max_memory_used;

    /// currently used memory in bytes
    unsigned long long m_cur_memory_used;

    /// maximum allowed document ttl (seconds) in cache
    unsigned int m_max_ttl;

    /// interval in seconds how often to compare real document and cached record
    unsigned int m_validation_interval;

    /// internal class
    class _chunk
    {
    public:
        _chunk(uint64_t t, std::shared_ptr<const Document> d) : m_last_update_time(t), m_last_access_time(t), m_doc(d)
        {
        }
        size_t size() const
        {
            return m_doc ? m_doc->size() : 0;
        }

        uint64_t m_last_update_time;
        uint64_t m_last_access_time;
        std::shared_ptr<const Document> m_doc;
    };

    /// the document cache
    std::list<_chunk> m_memory_cache;

    /// cache locker
    std::mutex m_mutex;

    /// check cache constraints (max memory, max ttl)
    void CleanupDocumentCache();

    /// increase m_cur_memory_used
    void addMemoryUsedStat(unsigned long long size);

    /// decrease m_cur_memory_used
    void decMemoryUsedStat(unsigned long long size);
};

}
}
#endif