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
