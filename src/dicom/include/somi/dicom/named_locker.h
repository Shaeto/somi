/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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