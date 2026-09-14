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
