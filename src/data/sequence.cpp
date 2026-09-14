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

#include <somi/data/sequence.h>
#include <dcmtk/ofstd/ofcond.h>
#include <time.h>
#include <somi/dsi.h>
#include <memory>

namespace somi
{

namespace data
{

int64_t AutoSequences::getValue(const std::string& name, bool create, bool flush)
{
    std::unique_lock locker(mutex_);
    int64_t value, start, end, step;

    somi::dsi::node* seq = seqs_.findSubStr(name);

    if (!seq)
    {
        if (!create)
            return 0;
        seq = seqs_.addSubItem(name.c_str(), true, true, 128, 128, 128);

        value = start = 1;
        step = 1;
        end = 0x7FFFFFFFFFFFFFFFLL;
    }
    else
    {
        value = seq->findi64(0, 1);
        start = seq->findi64(1, 1);
        end = seq->findi64(2, 0x7FFFFFFFFFFFFFFFLL);
        step = seq->findi64(3, 1);
    }

    int64_t new_value = value + step;
    if (new_value > end || new_value < start)
    {
        new_value = start;
    }
    seq->add64(0, new_value);
    seq->add64(4, time(0));

    dirty_ = true;

    if (flush)
    {
        write();
    }

    return value;
}

bool AutoSequences::setValue(const std::string& name, int64_t value)
{
    std::unique_lock locker(mutex_);

    somi::dsi::node* seq = seqs_.findSubStr(name);

    if (!seq)
    {
        seq = seqs_.addSubItem(name.c_str(), true, true, 128, 128, 128);
    }

    // set value
    seq->add64(0, value);
    seq->add64(4, time(0));

    dirty_ = true;

    return write();
}

bool AutoSequences::exists(const std::string& name) const
{
    std::unique_lock locker(mutex_);

    const somi::dsi::node* seq = seqs_.findSubStr(name);

    if (!seq)
        return false;

    const somi::dsi::tag_item* value = seq->findTag(0);

    return value && (value->flags & DSI_FLAG_INT64);
}

bool AutoSequences::remove(const std::string& name)
{
    std::unique_lock locker(mutex_);

    bool r = seqs_.remove(name.c_str());

    if (r)
        dirty_ = true;

    return r;
}

bool AutoSequences::init(bool overwrite, const std::string& name, int64_t value, int64_t start, int64_t end, int64_t step)
{
    std::unique_lock locker(mutex_);

    somi::dsi::node* seq = seqs_.findSubStr(name);

    if (seq && !overwrite)
        return true;

    if (!seq)
    {
        seq = seqs_.addSubItem(name.c_str(), true, true, 128, 128, 128);
    }

    seq->add64(0, value);
    seq->add64(1, start);
    seq->add64(2, end);
    seq->add64(3, step);
    seq->add64(4, time(0));

    dirty_ = true;

    return write();
}

void AutoSequences::read()
{
    if (!seqs_.read(seq_file_path_, true).good())
    {
        seqs_.close();
        seqs_.create();
    }
}

bool AutoSequences::write() const
{
    return !(dirty_ = !seqs_.write(seq_file_path_, true, true).good());
}

bool AutoSequences::flush() const
{
    std::unique_lock locker(mutex_);
    return write();
}

/// global definitions
static std::unique_ptr<AutoSequences> g_sequences;

void InitSequences(std::string seq_file_path)
{
    g_sequences = std::make_unique<AutoSequences>(seq_file_path);
}

void FreeSequences()
{
    g_sequences.reset();
}

AutoSequences* getSequences()
{
    return g_sequences.get();
}

}
}