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

#ifndef NSSOMI_DICOM_CONFORMANCE_HANDLER_H
#define NSSOMI_DICOM_CONFORMANCE_HANDLER_H

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmnet/assoc.h>
#include <somi/properties/aeaclentry.h>
#include <dcmtk/dcmnet/dul.h>
#include <functional>
#include <string_view>
#include <string>
#include <vector>
#include <unordered_map>

struct T_ASC_Parameters;

namespace SomiDicomConformance
{

class Handler
{
public:
    Handler()
    {
    }

    OFCondition iteratePresentationContexts(
        T_ASC_Parameters& params, const std::function<bool(DUL_PRESENTATIONCONTEXT*)>&) const;

    virtual OFCondition accept(
        T_ASC_Parameters& params, somi::props::AeACLEntry::AccessMode mode, bool acceptUnknownClassesAsStorage) const
        = 0;

protected:
private:
};

class DefaultHandlerSCU : public Handler
{
public:
    DefaultHandlerSCU();

    OFCondition accept(
        T_ASC_Parameters& params, somi::props::AeACLEntry::AccessMode mode, bool acceptUnknownClassesAsStorage) const override;

protected:
private:
};

class DefaultHandlerSCP : public Handler
{
public:
    DefaultHandlerSCP();

    OFCondition accept(
        T_ASC_Parameters& params, somi::props::AeACLEntry::AccessMode mode, bool acceptUnknownClassesAsStorage) const override;

protected:
private:
};

}

#endif  // NSSOMI_DICOM_CONFORMANCE_H