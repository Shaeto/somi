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

#ifndef BONEFISH_SERIALIZATION_EXPANDABLE_BUFFER_STREAM_HPP
#define BONEFISH_SERIALIZATION_EXPANDABLE_BUFFER_STREAM_HPP

#include <ostream>
#include <streambuf>

// поток для записи в bonefish::expandable_buffer

namespace bonefish
{

class expandable_buffer_streambuf : public std::streambuf
{
public:
    explicit expandable_buffer_streambuf(expandable_buffer& buffer) : m_buffer(buffer)
    {
    }

protected:
    int_type overflow(int_type ch) override
    {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
        {
            return traits_type::not_eof(ch);
        }

        m_buffer.write(traits_type::to_char_type(ch));
        return ch;
    }

    std::streamsize xsputn(const char* s, std::streamsize count) override
    {
        if (count > 0)
        {
            m_buffer.write(s, static_cast<std::size_t>(count));
        }
        return count;
    }

private:
    expandable_buffer& m_buffer;
};

class expandable_buffer_ostream : public std::ostream
{
public:
    explicit expandable_buffer_ostream(expandable_buffer& buffer) : std::ostream(&m_sb), m_sb(buffer)
    {
    }

private:
    expandable_buffer_streambuf m_sb;
};

}  // namespace bonefish

#endif  // BONEFISH_SERIALIZATION_WAMP_SERIALIZER_STREAM_HPP
