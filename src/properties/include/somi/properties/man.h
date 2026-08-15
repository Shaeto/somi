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

#ifndef NSSOMI_PROPERTIES_MANAGER_H
#define NSSOMI_PROPERTIES_MANAGER_H

#include <somi/properties/entities.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <memory>

namespace somi
{

namespace props
{

class Manager
{
public:
    Manager();

    virtual ~Manager();

    void start()
    {
        stopped_ = false;
        th_.reset(new std::thread(
            [this]()
            {
                run();
            }));
    }

    void stop()
    {
        stopped_ = true;
        if (th_ && th_->joinable())
        {
            cv_.notify_one();
            th_->join();
        }
    }

    Persistence& persistence()
    {
        return persistence_;
    }

protected:
    void run();

private:
    std::atomic<bool> stopped_;
    std::mutex mutex_;
    std::unique_ptr<std::thread> th_;
    std::condition_variable cv_;

    Persistence persistence_;
};

}
}
#endif  // NSSOMI_PROPERTIES_MANAGER_H