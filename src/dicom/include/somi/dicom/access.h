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