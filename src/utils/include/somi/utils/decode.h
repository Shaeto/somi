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

#ifndef NSSOMI_DECODE_H
#define NSSOMI_DECODE_H

#include <cstddef>
#include <string>
#include <string_view>

// Base16 Decoding
size_t Base16DecodeGetLength(size_t size);
size_t Base16Decode(void* dest, const void* src, size_t size);
std::string Base16Decode(std::string_view src);

// Base32 Decoding
size_t Base32DecodeGetLength(size_t size);
size_t Base32Decode(void* dest, const void* src, size_t size);
std::string Base32Decode(std::string_view src);

// Base64 Decoding
size_t Base64DecodeGetLength(size_t size);
size_t Base64Decode(void* dest, const void* src, size_t size);
std::string Base64Decode(std::string_view src);

// URL Safe Base64 Decoding
size_t Base64UDecodeGetLength(size_t size);
size_t Base64UDecode(void* dest, const void* src, size_t size);
std::string Base64UDecode(std::string_view src);

#endif  // NSSOMI_DECODE_H