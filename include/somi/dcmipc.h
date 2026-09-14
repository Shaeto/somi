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

#ifndef NSSOMI_DCMIPC_H
#define NSSOMI_DCMIPC_H

class OFLogger;

OFLogger somiGetLogger();

#define DCMIPC_TRACE(msg) OFLOG_TRACE(somiGetLogger(), msg)
#define DCMIPC_DEBUG(msg) OFLOG_DEBUG(somiGetLogger(), msg)
#define DCMIPC_INFO(msg) OFLOG_INFO(somiGetLogger(), msg)
#define DCMIPC_WARN(msg) OFLOG_WARN(somiGetLogger(), msg)
#define DCMIPC_ERROR(msg) OFLOG_ERROR(somiGetLogger(), msg)
#define DCMIPC_FATAL(msg) OFLOG_FATAL(somiGetLogger(), msg)

#endif
