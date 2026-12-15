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

    virtual ~Handler()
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