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
