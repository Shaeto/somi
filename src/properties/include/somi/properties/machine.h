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