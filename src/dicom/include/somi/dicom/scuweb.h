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

#ifndef NSSOMI_DICOM_WEB_SCU_H
#define NSSOMI_DICOM_WEB_SCU_H

#include <somi/dicom/scu.h>

#include <json/value.h>

enum class WebUploadMode
{
    Default,
    FileStream,
    DCMstream
};

/** Abstract base class for list command callbacks.
 */
class SomiDcmWebListCallback
{
public:
    /// default constructor
    SomiDcmWebListCallback(int cancelAfterNResponses [[maybe_unused]])
    {
        m_cancelAfterNResponses = 0;
    }

    /// destructor
    virtual ~SomiDcmWebListCallback()
    {
    }

    /** callback method that is called once for each incoming C-FIND-RSP message.
     *  @param responseCount number of current response
     *  @param response dataset of incoming response
     */
    virtual void callback(int responseCount, std::string& response) = 0;

protected:
    int m_cancelAfterNResponses;
};

namespace somi
{

namespace dicom
{

class scuweb : public scu
{
public:
    scuweb(const SomiLogger& logger, scu_context&& ctx);

    ~scuweb(void) override;

    OFCondition open(std::unique_ptr<somi::net::Connection> conn,
        const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device);

    OFCondition createAssociation() override;
    OFCondition requestAssociation() override;
    OFCondition releaseAssociation(bool abortAssoc) override;

    OFCondition addCommitContext() override;
    OFCondition addMPPSContext() override;

    OFCondition createPresentationContexts(const somi::net::DicomSession& session,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        T_ASC_SC_ROLE proposedRole = ASC_SC_ROLE_DEFAULT,
        bool skipUnknownSOPClasses = true) override;

    bool areSOPClassesAccepted(const std::unordered_map<std::string, int>& pSOPClasses) const override;

    bool hasRequestedPresentationContext(const std::string& SOPClassUID) override;

    virtual void startTimers();

    bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent) override;

protected:
    uint64_t m_nBytesReceived;
    uint64_t m_nBytesSent;
    uint64_t m_tStart;

private:
};

}
}
#endif  // NSSOMI_DICOM_WEB_SCU_H