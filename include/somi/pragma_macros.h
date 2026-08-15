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
