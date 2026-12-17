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
    AutoSequences(std::string seq_file_path) : seq_file_path_(seq_file_path), seqs_(somi::dsi::item_type_t::MAP)
    {
        read();
    }

    int64_t getValue(const std::string& name, bool create = false, bool flush = true);
    bool setValue(const std::string& name, int64_t value);
    bool init(bool overwrite,
        const std::string& name,
        int64_t value = 0,
        int64_t start = 0,
        int64_t end = 0x7FFFFFFFFFFFFFFF,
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
