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
