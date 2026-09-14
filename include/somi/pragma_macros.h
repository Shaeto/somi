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

#pragma once

#if defined(__INTEL_COMPILER) || defined(__ICC)
#	define	__COMPILER_NAME intel
#elif defined(__clang__)
#	define	__COMPILER_NAME clang
#elif defined(__GNUC__) || defined(__GNUG__)
#	define	__COMPILER_NAME GCC
#elif defined(_MSC_VER)
#	define	__COMPILER_NAME msvs
#else
#	error Unknown compiler
#endif

#define _DEF_STR(s) #s
#define _DEF_STR_JOIN(x,y) _DEF_STR(x ## y)

#ifdef _MSC_VER
#	define __PRAGMA_STR(x) 
#	define __PRAGMA_DEF(compiler,x) 
#else
#	define __PRAGMA_STR(x) _Pragma (#x)
#	define __PRAGMA_DEF(compiler,x) __PRAGMA_STR(compiler diagnostic x)
#endif

#define __WARNING_PUSH()			__PRAGMA_DEF(__COMPILER_NAME, push)
#define __WARNING_POP()				__PRAGMA_DEF(__COMPILER_NAME, pop)
#define __WARNING_DISABLE(option)	__PRAGMA_DEF(__COMPILER_NAME, ignored _DEF_STR_JOIN(-W,option))
