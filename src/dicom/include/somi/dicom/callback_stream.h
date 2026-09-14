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

#ifndef NSSOMI_CALLBACK_STREAM_H
#define NSSOMI_CALLBACK_STREAM_H

#include <stddef.h>
#include <sys/types.h>
#include <ostream>
#include <cstdint>

/// @brief Stream callback interface.
/// @see http://ilab.usc.edu/sdoc/html/d1/d0d/stdiobuf_8cc_source.html
struct SomiStreamCallback
{
    virtual ~SomiStreamCallback() = default;

    /**
     * @brief Stream callback.
     * @param data Pointer to the data block.
     * @param data_size Data block size.
     * @return The number of processed bytes.
     */
    virtual ssize_t onDataAvailable(const uint8_t* data, size_t data_size) = 0;
};

/// @brief Output stream with callback.
class SomiStreamWithCallback : public std::ostream
{
public:
    SomiStreamWithCallback(SomiStreamCallback* callback);
    ~SomiStreamWithCallback();
};

#endif
