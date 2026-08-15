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