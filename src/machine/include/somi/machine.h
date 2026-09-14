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

#ifndef NSSOMI_MACHINE_H
#define NSSOMI_MACHINE_H

#include <somi/interface/machine.h>
#include <string>

namespace somi
{

class Machine : public somi::IMachine
{
public:
    Machine(const std::string& var_db_path);

    ~Machine() override = default;

    bool getLocalHardwareId(std::string& hid, const std::string& hwaddr = "") const override;
    bool getLocalSerialNumber(std::string& serialNum) const override;

private:
    std::string m_var_db_path;
};

}

#endif  /// NSSOMI_MACHINE_H