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

#include <somi/dicom/error.h>
#include <somi/dicom/named_locker.h>
#include <dcmtk/ofstd/ofcond.h>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>

OFCondition SomiNamedLocker::lock(const std::string& name)
{
    try
    {
        std::shared_ptr<std::mutex> named_mutex;
        {
            // m_mutex lock scope
            std::lock_guard lg(m_mutex);
            auto it = m_locks.find(name);
            if (it != m_locks.end())
            {
                named_mutex = it->second;
            }
            else
            {
                named_mutex = std::make_shared<std::mutex>();
                named_mutex->lock();
                m_locks[name] = named_mutex;
                return EC_Normal;
            }
        }
        named_mutex->lock();  // lock the name-specific mutex (see argument 'name')
        {
            // m_mutex lock scope
            std::lock_guard lg(m_mutex);
            m_locks.try_emplace(name, named_mutex);
        }
        return EC_Normal;
    }
    catch (const std::system_error& e)
    {
        return EC_LockError;
    }
}

/**
 * @brief Unlocks the mutex for the given name.
 * @param name - name or path for which the mutex was locked
 */
OFCondition SomiNamedLocker::unlock(const std::string& name)
{
    try
    {
        std::lock_guard lg(m_mutex);
        auto it = m_locks.find(name);
        if (it != m_locks.end())
        {
            auto named_mutex = it->second;
            m_locks.erase(it);
            named_mutex->unlock();
        }
        return EC_Normal;
    }
    catch (const std::system_error& e)
    {
        return EC_UnlockError;
    }
}
