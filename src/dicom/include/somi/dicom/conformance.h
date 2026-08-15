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