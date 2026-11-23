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

#ifndef NSSOMI_ENCODE_H
#define NSSOMI_ENCODE_H

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Base16 Encoding
[[nodiscard]] unsigned long Base16EncodeGetLength(unsigned long size);
unsigned long Base16Encode(void* dest, const void* src, unsigned long size);
[[nodiscard]] std::string Base16Encode(const void* src, unsigned long size);
[[nodiscard]] std::string Base16Encode(std::string_view src);
[[nodiscard]] std::string Base16Encode(const std::vector<unsigned char>& src);

// Base32 Encoding
[[nodiscard]] unsigned long Base32EncodeGetLength(unsigned long size);
unsigned long Base32Encode(void* dest, const void* src, unsigned long size);
[[nodiscard]] std::string Base32Encode(const void* src, unsigned long size);
[[nodiscard]] std::string Base32Encode(std::string_view src);
[[nodiscard]] std::string Base32Encode(const std::vector<unsigned char>& src);

// Base64 Encoding
[[nodiscard]] unsigned long Base64EncodeGetLength(unsigned long size);
unsigned long Base64Encode(void* dest, const void* src, unsigned long size);
[[nodiscard]] std::string Base64Encode(const void* src, unsigned long size);
[[nodiscard]] std::string Base64Encode(std::string_view src);
[[nodiscard]] std::string Base64Encode(const std::vector<unsigned char>& src);

// URL-Safe Base64 Encoding
[[nodiscard]] unsigned long Base64UEncodeGetLength(unsigned long size);
unsigned long Base64UEncode(void* dest, const void* src, unsigned long size);
[[nodiscard]] std::string Base64UEncode(const void* src, unsigned long size);
[[nodiscard]] std::string Base64UEncode(std::string_view src);
[[nodiscard]] std::string Base64UEncode(const std::vector<unsigned char>& src);

#endif  // NSSOMI_ENCODE_H