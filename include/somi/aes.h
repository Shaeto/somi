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

#ifndef NSSOMI_DICOM_AES_H
#define NSSOMI_DICOM_AES_H

#include <somi/logfactory.h>
#include <somi/net/statistic.h>

#ifndef AES_ONLY_REMOTES
class SomiAeLocalManager;
class SomiAeACLManager;
#endif

class SomiAeRemoteManager;

class SomiAES : public SomiLogger, public somi::net::Statistic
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
    void updateDICOMSent(unsigned long studies, unsigned long images);

    void updateDICOMReceived(unsigned long studies, unsigned long images, unsigned long duplicates);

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

    std::string get_aeDefaultManufacturer(void);

    std::string get_aeDefaultManufacturerModelName(void);

    std::string get_aeDefaultSoftwareVersion(void);

    bool get_aeDefaultAcceptUnknownSOPClasses(void) const;

    bool get_aeDefaultLoadPrivateDict(void) const;

    bool get_aeDefaultTryProxyUsingGet(void) const;

    unsigned int get_aeDefaultTimeout(void) const;

    unsigned int getTimeout(unsigned int value) const;

    unsigned int get_aeDefaultMaxNumPatientsInFindResult(void) const;

    unsigned int get_aeDefaultMaxNumStudiesInFindResult(void) const;

    unsigned int get_aeDefaultMaxNumSeriesInFindResult(void) const;

    unsigned int get_aeDefaultMaxNumImagesInFindResult(void) const;

    unsigned int get_aeDefaultMaxNumOrdersInFindResult(void) const;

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

    void updateNetworkStatistic(
        uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time) override;

private:
    bool m_opened;
};
#endif  // NSSOMI_DICOM_AES_H