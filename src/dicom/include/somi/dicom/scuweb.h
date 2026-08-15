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