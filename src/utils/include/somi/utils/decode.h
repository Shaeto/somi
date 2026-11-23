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

#ifndef NSSOMI_DECODE_H
#define NSSOMI_DECODE_H

#include <cstddef>
#include <string>
#include <string_view>

// Base16 Decoding
[[nodiscard]] size_t Base16DecodeGetLength(size_t size);
[[nodiscard]] size_t Base16Decode(void* dest, const void* src, size_t size);
[[nodiscard]] std::string Base16Decode(std::string_view src);

// Base32 Decoding
[[nodiscard]] size_t Base32DecodeGetLength(size_t size);
[[nodiscard]] size_t Base32Decode(void* dest, const void* src, size_t size);
[[nodiscard]] std::string Base32Decode(std::string_view src);

// Base64 Decoding
[[nodiscard]] size_t Base64DecodeGetLength(size_t size);
[[nodiscard]] size_t Base64Decode(void* dest, const void* src, size_t size);
[[nodiscard]] std::string Base64Decode(std::string_view src);

// URL Safe Base64 Decoding
[[nodiscard]] size_t Base64UDecodeGetLength(size_t size);
[[nodiscard]] size_t Base64UDecode(void* dest, const void* src, size_t size);
[[nodiscard]] std::string Base64UDecode(std::string_view src);

#endif  // NSSOMI_DECODE_H