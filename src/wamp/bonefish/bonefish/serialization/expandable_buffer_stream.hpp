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
