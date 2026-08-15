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

#ifndef NSSOMI_HASHES_H
#define NSSOMI_HASHES_H

#include <stddef.h>
#include <string_view>

unsigned char balancingHash(const char *data, size_t len);
unsigned char balancingHash(std::string_view data);

// http://www.azillionmonkeys.com/qed/hash.html
unsigned int SuperFastHash (const char * data, size_t len);
unsigned int SuperFastHash (std::string_view data);

#endif
