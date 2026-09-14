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

#ifndef NSSOMI_DICOM_CONFORMANCE_H
#define NSSOMI_DICOM_CONFORMANCE_H

#include <somi/dicom/syntax.h>
#include <unordered_map>

namespace somi
{

namespace dicom
{

class Conformance : public SyntaxConfiguration
{
public:
    Conformance();

    bool init();

protected:
private:
};

class SomiConformanceSCU : public Conformance
{
public:
    SomiConformanceSCU();

protected:
private:
};

class SomiConformanceSCP : public Conformance
{
public:
    SomiConformanceSCP();

protected:
private:
};

// получить ссылку на базовую конфигурацию DICOM SCU
const Conformance& getSomiDefaultConformanceSCU();

// получить ссылку на базовую конфигурацию DICOM SCP
const Conformance& getSomiDefaultConformanceSCP();

/** инициализация базовых конфигураций
 *  ВНИМАНИЕ! этот метод обязательно нужно вызывать
 *  при инициализации приложения ДО того как начнут возникать
 *  конкурентные вызовы getSomiDefaultConformanceXXX
 */
bool InitSOMIDefaultConformance();

}
}
#endif  // NSSOMI_DICOM_CONFORMANCE_H