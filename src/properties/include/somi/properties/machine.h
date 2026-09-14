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

#ifndef NSSOMI_PROPERTIES_MACHINE_CLASSES_H
#define NSSOMI_PROPERTIES_MACHINE_CLASSES_H

#include <stdint.h>
#include <string>
#include <string_view>

namespace somi
{

namespace props
{

// вспомогательный класс для чтения аппаратного номера продукта
// предназначен для скалярного использования
class HardwareID
{
public:
    /// default constructor
    HardwareID([[maybe_unused]] std::string_view hid = std::string_view{})
    {
    }

    std::string get() const;

    void set(std::string value);

private:
};

// вспомогательный класс для чтения серийного номера продукта
// предназначен для скалярного использования
class SerialNumber
{
public:
    /// default constructor
    SerialNumber([[maybe_unused]] std::string_view sn = std::string_view{})
    {
    }

    std::string get() const;

    void set(std::string value);

private:
};

}
}
#endif  // NSSOMI_PROPERTIES_MACHINE_CLASSES_H