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

#include <somi/vendor.h>
#include <somi/utils/utils.h>
#include <somi/dicom/scu.h>
#include <somi/dicom/scuweb.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/net/connection.h>
#include <memory>
#include <optional>
#include <string>
#include <utility>

class SomiLogger;
namespace somi {
namespace net {
class Address;
}  // namespace net
}  // namespace somi

#define DEF_DBCONNSTRING "dbname=" VENDOR_SPECIFIC_DATABASE

namespace somi
{

namespace dicom
{

/* ---------------- class scuweb ---------------- */
scuweb::scuweb(const SomiLogger& logger, scu_context&& ctx) : scu(logger, std::move(ctx))
{
    m_nBytesReceived = 0;
    m_nBytesSent = 0;
    m_tStart = 0;
}

scuweb::~scuweb(void)
{
    scuweb::close();
}

OFCondition scuweb::open(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,

    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    return scu::init(std::move(conn), callingAddress, calledAddress, idx_local_device, idx_remote_device);
}

void scuweb::startTimers()
{
    m_tStart = getTimeMilliseconds();
}

OFCondition scuweb::requestAssociation()
{
    OFCondition cond = EC_Normal;
    //_somiLOG_DEBUG("scuweb::requestAssociation call");

    return cond;
}

OFCondition scuweb::createAssociation()
{
    // loopback
    OFCondition cond = EC_Normal;
    //_somiLOG_DEBUG("scuweb::createAssociation call");
    return EC_Normal;
}

OFCondition scuweb::releaseAssociation(bool /*abortAssoc*/)
{
    return EC_Normal;
}

OFCondition scuweb::addCommitContext()
{
    //_somiLOG_DEBUG("scuweb::addCommitContext call");
    return EC_Normal;
}

OFCondition scuweb::addMPPSContext()
{
    //_somiLOG_DEBUG("scuweb::addMPPSContext call");
    return EC_Normal;
}

OFCondition scuweb::createPresentationContexts([[maybe_unused]] const somi::net::DicomSession&,
    [[maybe_unused]] const std::unordered_map<std::string, std::unordered_map<std::string, int>>&
        pSOPClassesAndTransferSyntaxes,
    [[maybe_unused]] T_ASC_SC_ROLE proposedRole,
    [[maybe_unused]] bool skipUnknownSOPClasses)
{
    // loopback
    //_somiLOG_DEBUG("scuweb::createPresentationContexts call");

    OFCondition cond = EC_Normal;

    return cond;
}

bool scuweb::areSOPClassesAccepted([[maybe_unused]] const std::unordered_map<std::string, int>& pSOPClasses) const
{
    // OFCondition cond = EC_NotYetImplemented;
    //_somiLOG_DEBUG("scuweb::areSOPClassesAccepted call");
    return true;
}

bool scuweb::hasRequestedPresentationContext([[maybe_unused]] const std::string& SOPClassUID)
{
    //_somiLOG_DEBUG("scuweb::hasRequestedPresentationContext call");

    bool found = true;

    return found;
}

bool scuweb::getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent)
{
    if (bytesReceived != nullptr)
    {
        *bytesReceived = m_nBytesReceived;
    }

    if (bytesSent != nullptr)
    {
        *bytesSent = m_nBytesSent;
    }

    return false;
}

}
}