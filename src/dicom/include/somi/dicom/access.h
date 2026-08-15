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

#ifndef NSSOMI_DICOM_CLASS_ACCESS_MODE_H
#define NSSOMI_DICOM_CLASS_ACCESS_MODE_H

#include <string>

namespace somi
{

namespace dicom
{

const int AccessLevelRead = 1;
const int AccessLevelWrite = 2;

// получить сведения о оказываемом режиме доступа к данным
// оказываемым при обращении к сервису указанного класса
// результат есть побитовая комбинация масок из AccessLevel
int getClassAccessLevel(const std::string& SOPClassUID, int default_level = AccessLevelRead | AccessLevelWrite);

// отображения уровня в строку
std::string showClassAccessLevel(int level);

}
}
#endif  // NSSOMI_DICOM_CLASS_ACCESS_MODE_H