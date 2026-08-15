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

#ifndef NSSOMI_SEQUENCE_H
#define NSSOMI_SEQUENCE_H

#include <somi/dsi.h>
#include <stdint.h>
#include <mutex>
#include <string>

namespace somi
{

namespace data
{

class AutoSequences
{
public:
    AutoSequences(std::string seq_file_path) : seq_file_path_(seq_file_path)
    {
        read();
    }

    int64_t getValue(const std::string& name, bool create = false, bool flush = true);
    bool setValue(const std::string& name, int64_t value);
    bool init(bool overwrite,
        const std::string& name,
        int64_t value = 0,
        int64_t start = 0,
        int64_t end = 0x7FFFFFFF,
        int64_t step = 1);
    bool exists(const std::string& name) const;
    bool remove(const std::string& name);

    bool flush() const;

private:
    void read();
    bool write() const;

    std::string seq_file_path_;
    mutable std::mutex mutex_;
    mutable bool dirty_ = false;

    somi::dsi::node seqs_;
};

void InitSequences(std::string seq_file_path);

void FreeSequences();

AutoSequences* getSequences();

}
}
#endif
