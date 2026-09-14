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

#ifndef NSSOMI_NAMED_LOCKER_H
#define NSSOMI_NAMED_LOCKER_H

#include <dcmtk/ofstd/ofcond.h>

#include <memory>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

/// @brief Named locker.
class SomiNamedLocker
{
public:
    SomiNamedLocker()
    {
        // empty
    }

    ~SomiNamedLocker()
    {
        // empty
    }

    SomiNamedLocker& operator=(const SomiNamedLocker&) = delete;
    SomiNamedLocker(const SomiNamedLocker&) = delete;

    /**
     * @brief Locks the mutex for the given name.
     * @param name - name or path for which the mutex should be locked
     */
    OFCondition lock(const std::string& name);

    /**
     * @brief Unlocks the mutex for the given name.
     * @param name - name or path for which the mutex was locked
     */
    OFCondition unlock(const std::string& name);

private:
    typedef std::unordered_map<std::string, std::shared_ptr<std::mutex>> TLockMap;

    std::mutex m_mutex;
    TLockMap m_locks;
};

#endif  // NSSOMI_NAMED_LOCKER_H