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

#ifndef NSSOMI_ENCODE_H
#define NSSOMI_ENCODE_H

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Base16 Encoding
unsigned long Base16EncodeGetLength(unsigned long size);
unsigned long Base16Encode(void* dest, const void* src, unsigned long size);
std::string Base16Encode(const void* src, unsigned long size);
std::string Base16Encode(std::string_view src);
std::string Base16Encode(const std::vector<unsigned char>& src);

// Base32 Encoding
unsigned long Base32EncodeGetLength(unsigned long size);
unsigned long Base32Encode(void* dest, const void* src, unsigned long size);
std::string Base32Encode(const void* src, unsigned long size);
std::string Base32Encode(std::string_view src);
std::string Base32Encode(const std::vector<unsigned char>& src);

// Base64 Encoding
unsigned long Base64EncodeGetLength(unsigned long size);
unsigned long Base64Encode(void* dest, const void* src, unsigned long size);
std::string Base64Encode(const void* src, unsigned long size);
std::string Base64Encode(std::string_view src);
std::string Base64Encode(const std::vector<unsigned char>& src);

#endif  // NSSOMI_ENCODE_H