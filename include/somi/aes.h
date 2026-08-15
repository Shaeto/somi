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

#ifndef NSSOMI_DICOM_AES_H
#define NSSOMI_DICOM_AES_H

#include <somi/logfactory.h>
#include <somi/statistics.h>

#ifndef AES_ONLY_REMOTES
class SomiAeLocalManager;
class SomiAeACLManager;
#endif

class SomiAeRemoteManager;

class SomiAES : public SomiLogger, public SomiNetworkStatistics
{
public:
    SomiAES();
    ~SomiAES() override;

    bool open(void);
    void close(void);

#ifndef AES_ONLY_REMOTES
    SomiAeLocalManager* getLocalAEManager();
    SomiAeACLManager* getACLManager();
#endif
    SomiAeRemoteManager* getRemoteAEManager();

#ifndef AES_ONLY_REMOTES
    void enableServices(bool value);
#endif

    // scalars
    void updateDICOMSent(unsigned studies, unsigned images);

    void updateDICOMReceived(unsigned studies, unsigned images, unsigned int duplicates);

    int get_aeResetToDefaults(void);

    bool set_aeResetToDefaults(int value);

#ifndef AES_ONLY_REMOTES
    unsigned int get_aeLocalNumber(void) const;
#endif

    uint64_t get_aeBytesReceived(void) const;

    uint64_t get_aeBytesSent(void) const;

    uint64_t get_aeReceiveTime(void) const;

    uint64_t get_aeTransmitTime(void) const;

    unsigned int get_priorStudiesRequests() const;
    void update_priorStudiesRequests(unsigned int value);

    unsigned int get_proxyCFindRequests() const;
    void update_proxyCFindRequests(unsigned int value);

    unsigned int get_proxyCMoveRequests() const;
    void update_proxyCMoveRequests(unsigned int value);

    unsigned int get_proxyWorklistRequests() const;
    void update_proxyWorklistRequests(unsigned int value);

    unsigned int get_proxyCommitmentRequests() const;
    void update_proxyCommitmentRequests(unsigned int value);

    std::string get_aeDefaultSupportedCharacterSet(void);

    std::string get_aeDefaultSOPClass(void);

    std::string get_aeDefaultDeviceSerialNumber(void);

    std::string get_aeDefaultManufacturer(void);

    std::string get_aeDefaultManufacturerModelName(void);

    std::string get_aeDefaultSoftwareVersion(void);

    bool get_aeDefaultAcceptUnknownSOPClasses(void) const;

    bool get_aeDefaultLoadPrivateDict(void) const;

    bool get_aeDefaultTryProxyUsingGet(void) const;

    unsigned int get_aeDefaultTimeout(void) const;

    unsigned int getTimeout(unsigned int value) const;

    int get_aeDefaultMaxNumPatientsInFindResult(void) const;

    int get_aeDefaultMaxNumStudiesInFindResult(void) const;

    int get_aeDefaultMaxNumSeriesInFindResult(void) const;

    int get_aeDefaultMaxNumImagesInFindResult(void) const;

    int get_aeDefaultMaxNumOrdersInFindResult(void) const;

    bool get_aeTCPNagleDelay(void) const;

    unsigned int get_aeDefaultRemoteUnknownPort(void) const;

    bool get_aeDefaultRemoteCMoveStoreSyntaxRenegotiation() const;

    bool correctUIDPadding() const
    {
        return false;
    }

protected:
#ifndef AES_ONLY_REMOTES
    SomiAeLocalManager* m_local_aes;
    SomiAeACLManager* m_acl;
#endif
    SomiAeRemoteManager* m_remote_aes;

private:
    bool m_opened;
};
#endif  // NSSOMI_DICOM_AES_H