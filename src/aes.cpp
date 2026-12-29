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

#include <dcmtk/dcmdata/dcdict.h>
#include <somi/globals.h>
#include <somi/properties/library.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <stdint.h>
#include <stdlib.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/properties/aeacltable.h>
#include <somi/properties/aelocaltable.h>
#include <somi/properties/aeremotetable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/scalars.h>

#ifndef AES_ONLY_REMOTES
#include <somi/dicom/dictionary.h>
#include <somi/localaes.h>
#include <somi/acl.h>
#endif

#include <somi/remoteaes.h>
#include <somi/aes.h>
#include <somi/properties/man.h>
#include <functional>
#include <string>

SomiAES::SomiAES() : SomiLogger(getLogStorageFactory(), SOMI_AEMANAGER_LOG)
{
#ifndef AES_ONLY_REMOTES
    m_local_aes = NULL;
    m_acl = NULL;
#endif
    m_remote_aes = NULL;

    m_opened = false;
}

SomiAES::~SomiAES()
{
    close();
}

bool SomiAES::open(void)
{
    // int timeout = 30;

    if (m_opened)
        return false;

    _somiLOG_INFO("GetHostByAddr disabled");
    dcmDisableGethostbyaddr.set(true);

#if 0
    // мы больше не используем глобальные таймауты dcmtk
    _somiVLOG_INFO("outgoing connection timeout = %d", timeout);
    dcmConnectionTimeout.set(30);
    dcmAcceptConnectionTimeout.set(3);
    dcmSocketReadTimeout.set(900);
#endif

#ifndef AES_ONLY_REMOTES
    m_acl = new SomiAeACLManager(getPropertiesManager()->persistence().get_aeACLTable());
    m_acl->open();
    _somiLOG_INFO("ACL manager started");

    m_local_aes = new SomiAeLocalManager(getPropertiesManager()->persistence().get_aeLocalTable());
    m_local_aes->open();
    _somiLOG_INFO("Local AE manager started");
#endif

    m_remote_aes = new SomiAeRemoteManager(getPropertiesManager()->persistence().get_aeRemoteTable());
    m_remote_aes->open();
    _somiLOG_INFO("Remote AE manager started");

    getPropertiesManager()->persistence().get_aeTCPNagleDelay().addEventListener(
        somi::props::ScalarEntity<somi::props::AeTCPNagleDelayScalar>::EventType::kAny,
        "AES_onchange_aeTCPNagleDelay",
        [this]([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            if (scalar.aeTCPNagleDelay)
            {
                _somiLOG_WARN("Enable Nagle algorithm");
            }
            else
            {
                _somiLOG_WARN("Disable Nagle algorithm");
            }
#ifdef _MSC_VER
            _putenv_s("TCP_NODELAY", scalar.aeTCPNagleDelay ? "0" : "1");
#else
            setenv("TCP_NODELAY", scalar.aeTCPNagleDelay ? "0" : "1", 1);
#endif
        });

    getPropertiesManager()->persistence().get_aeDefaultLoadPrivateDict().addEventListener(
        somi::props::ScalarEntity<somi::props::AeDefaultLoadPrivateDictScalar>::EventType::kSet,
        "AES_onchange_aeDefaultLoadPrivateDict",
        [this]([[maybe_unused]] auto et, const auto& scalar, [[maybe_unused]] const auto& scalar_meta)
        {
            if (scalar.aeDefaultLoadPrivateDict)
            {
                _somiLOG_WARN("Loading DICOM private dictionaries");
                dcmDataDict.wrlock().reloadDictionaries(true, true);
                dcmDataDict.wrunlock();
#ifndef AES_ONLY_REMOTES
                deAllowDicomPrivateDictionary.set(scalar.aeDefaultLoadPrivateDict);
                SomiLoadDictionaries();
#endif
            }
            else
            {
                _somiLOG_WARN("Unloading DICOM private dictionaries");
                dcmDataDict.wrlock().reloadDictionaries(true, true);
                dcmDataDict.wrunlock();
#ifndef AES_ONLY_REMOTES
                deAllowDicomPrivateDictionary.set(scalar.aeDefaultLoadPrivateDict);
                SomiLoadDictionaries();
#endif
            }
        });

    m_opened = true;

    return true;
}

void SomiAES::close()
{
    if (!m_opened)
        return;

    getPropertiesManager()->persistence().get_aeTCPNagleDelay().removeEventListener(
        somi::props::ScalarEntity<somi::props::AeTCPNagleDelayScalar>::EventType::kAny, "AES_onchange_aeTCPNagleDelay");

    getPropertiesManager()->persistence().get_aeDefaultLoadPrivateDict().removeEventListener(
        somi::props::ScalarEntity<somi::props::AeDefaultLoadPrivateDictScalar>::EventType::kAny,
        "AES_onchange_aeDefaultLoadPrivateDict");

    if (m_remote_aes)
    {
        _somiLOG_INFO("Stopping Local AE manager...");
        delete m_remote_aes;
        m_remote_aes = NULL;
    }
#ifndef AES_ONLY_REMOTES
    if (m_local_aes)
    {
        _somiLOG_INFO("Stopping Local AE manager...");
        delete m_local_aes;
        m_local_aes = NULL;
    }
    if (m_acl)
    {
        _somiLOG_INFO("Stopping ACL manager...");
        delete m_acl;
        m_acl = NULL;
    }
#endif

    m_opened = false;
}

#ifndef AES_ONLY_REMOTES
SomiAeLocalManager* SomiAES::getLocalAEManager()
{
    return m_local_aes;
}

SomiAeACLManager* SomiAES::getACLManager()
{
    return m_acl;
}
#endif

SomiAeRemoteManager* SomiAES::getRemoteAEManager()
{
    return m_remote_aes;
}

// scalars

void SomiAES::updateDICOMSent(unsigned long studies, unsigned long images)
{
    if (images)
        getPropertiesManager()->persistence().get_aeObjectsSent().update(
            [images](auto& scalar) -> bool
            {
                scalar.aeObjectsSent += static_cast<uint32_t>(images);
                return true;
            });

    if (studies)
        getPropertiesManager()->persistence().get_aeStudiesSent().update(
            [studies](auto& scalar) -> bool
            {
                scalar.aeStudiesSent += static_cast<uint32_t>(studies);
                return true;
            });
}

void SomiAES::updateDICOMReceived(unsigned long studies, unsigned long images, unsigned long duplicates)
{
    if (images)
        getPropertiesManager()->persistence().get_aeObjectsReceived().update(
            [images](auto& scalar) -> bool
            {
                scalar.aeObjectsReceived += static_cast<uint32_t>(images);
                return true;
            });

    if (duplicates)
        getPropertiesManager()->persistence().get_aeObjectsDuplicatesReceived().update(
            [duplicates](auto& scalar) -> bool
            {
                scalar.aeObjectsDuplicatesReceived += static_cast<uint32_t>(duplicates);
                return true;
            });

    if (studies)
        getPropertiesManager()->persistence().get_aeStudiesReceived().update(
            [studies](auto& scalar) -> bool
            {
                scalar.aeStudiesReceived += static_cast<uint32_t>(studies);
                return true;
            });
}

void SomiAES::updateNetworkStatistic(
    uint64_t received, uint64_t receive_time, uint64_t sent, [[maybe_unused]] uint64_t sent_orig, uint64_t transmit_time)
{
    if (received)
        getPropertiesManager()->persistence().get_aeBytesReceived().update(
            [received](auto& scalar) -> bool
            {
                scalar.aeBytesReceived += received;
                return true;
            });

    if (sent)
        getPropertiesManager()->persistence().get_aeBytesSent().update(
            [sent](auto& scalar) -> bool
            {
                scalar.aeBytesSent += sent;
                return true;
            });

    if (receive_time)
        getPropertiesManager()->persistence().get_aeReceiveTime().update(
            [receive_time](auto& scalar) -> bool
            {
                scalar.aeReceiveTime += receive_time;
                return true;
            });

    if (transmit_time)
        getPropertiesManager()->persistence().get_aeTransmitTime().update(
            [transmit_time](auto& scalar) -> bool
            {
                scalar.aeTransmitTime += transmit_time;
                return true;
            });
}

unsigned int SomiAES::get_priorStudiesRequests() const
{
    return getPropertiesManager()->persistence().get_priorStudiesRequests().get().priorStudiesRequests;
}

void SomiAES::update_priorStudiesRequests(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_priorStudiesRequests().update(
            [&value](somi::props::PriorStudiesRequestsScalar::scalar_type& scalar) -> bool
            {
                scalar.priorStudiesRequests += value;
                return true;
            });
}

unsigned int SomiAES::get_proxyCFindRequests() const
{
    return getPropertiesManager()->persistence().get_proxyCFindRequests().get().proxyCFindRequests;
}

void SomiAES::update_proxyCFindRequests(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_proxyCFindRequests().update(
            [&value](somi::props::ProxyCFindRequestsScalar::scalar_type& scalar) -> bool
            {
                scalar.proxyCFindRequests += value;
                return true;
            });
}

unsigned int SomiAES::get_proxyCMoveRequests() const
{
    return getPropertiesManager()->persistence().get_proxyCMoveRequests().get().proxyCMoveRequests;
}

void SomiAES::update_proxyCMoveRequests(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_proxyCMoveRequests().update(
            [&value](somi::props::ProxyCMoveRequestsScalar::scalar_type& scalar) -> bool
            {
                scalar.proxyCMoveRequests += value;
                return true;
            });
}

unsigned int SomiAES::get_proxyWorklistRequests() const
{
    return getPropertiesManager()->persistence().get_proxyWorklistRequests().get().proxyWorklistRequests;
}

void SomiAES::update_proxyWorklistRequests(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_proxyWorklistRequests().update(
            [&value](somi::props::ProxyWorklistRequestsScalar::scalar_type& scalar) -> bool
            {
                scalar.proxyWorklistRequests += value;
                return true;
            });
}

unsigned int SomiAES::get_proxyCommitmentRequests() const
{
    return getPropertiesManager()->persistence().get_proxyCommitmentRequests().get().proxyCommitmentRequests;
}

void SomiAES::update_proxyCommitmentRequests(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_proxyCommitmentRequests().update(
            [&value](somi::props::ProxyCommitmentRequestsScalar::scalar_type& scalar) -> bool
            {
                scalar.proxyCommitmentRequests += value;
                return true;
            });
}

int SomiAES::get_aeResetToDefaults(void)
{
    return 0;
}

bool SomiAES::set_aeResetToDefaults([[maybe_unused]] int value)
{
    return true;
}

uint64_t SomiAES::get_aeBytesReceived(void) const
{
    return getPropertiesManager()->persistence().get_aeBytesReceived().get().aeBytesReceived;
}

uint64_t SomiAES::get_aeBytesSent(void) const
{
    return getPropertiesManager()->persistence().get_aeBytesSent().get().aeBytesSent;
}

uint64_t SomiAES::get_aeReceiveTime(void) const
{
    return getPropertiesManager()->persistence().get_aeReceiveTime().get().aeReceiveTime;
}

uint64_t SomiAES::get_aeTransmitTime(void) const
{
    return getPropertiesManager()->persistence().get_aeTransmitTime().get().aeTransmitTime;
}

std::string SomiAES::get_aeDefaultSupportedCharacterSet(void)
{
    return getPropertiesManager()->persistence().get_aeDefaultSupportedCharacterSet().get().aeDefaultSupportedCharacterSet;
}

std::string SomiAES::get_aeDefaultSOPClass(void)
{
    return getPropertiesManager()->persistence().get_aeDefaultSOPClass().get().aeDefaultSOPClass;
}

std::string SomiAES::get_aeDefaultManufacturer(void)
{
    return getPropertiesManager()->persistence().get_aeDefaultManufacturer().get().aeDefaultManufacturer;
}

std::string SomiAES::get_aeDefaultManufacturerModelName(void)
{
    return getPropertiesManager()->persistence().get_aeDefaultManufacturerModelName().get().aeDefaultManufacturerModelName;
}

std::string SomiAES::get_aeDefaultSoftwareVersion(void)
{
    return getPropertiesManager()->persistence().get_aeDefaultSoftwareVersion().get().aeDefaultSoftwareVersion;
}

bool SomiAES::get_aeDefaultAcceptUnknownSOPClasses(void) const
{
    return getPropertiesManager()->persistence().get_aeDefaultAcceptUnknownSOPClasses().get().aeDefaultAcceptUnknownSOPClasses;
}

bool SomiAES::get_aeDefaultLoadPrivateDict(void) const
{
    return getPropertiesManager()->persistence().get_aeDefaultLoadPrivateDict().get().aeDefaultLoadPrivateDict;
}

bool SomiAES::get_aeDefaultTryProxyUsingGet(void) const
{
    return getPropertiesManager()->persistence().get_aeDefaultTryProxyUsingGet().get().aeDefaultTryProxyUsingGet;
}

unsigned int SomiAES::get_aeDefaultTimeout(void) const
{
    return getPropertiesManager()->persistence().get_aeDefaultTimeout().get().aeDefaultTimeout;
}

unsigned int SomiAES::getTimeout(unsigned int value) const
{
    unsigned int timeout = value > 0 ? value : get_aeDefaultTimeout();

    if (timeout > getTimeoutUpperLimit())
        timeout = 0;

    if (timeout == 0)
        timeout = 60;

    return timeout;
}

unsigned int SomiAES::get_aeDefaultMaxNumPatientsInFindResult(void) const
{
    return getPropertiesManager()
        ->persistence()
        .get_aeDefaultMaxNumPatientsInFindResult()
        .get()
        .aeDefaultMaxNumPatientsInFindResult;
}

unsigned int SomiAES::get_aeDefaultMaxNumStudiesInFindResult(void) const
{
    return getPropertiesManager()
        ->persistence()
        .get_aeDefaultMaxNumStudiesInFindResult()
        .get()
        .aeDefaultMaxNumStudiesInFindResult;
}

unsigned int SomiAES::get_aeDefaultMaxNumSeriesInFindResult(void) const
{
    return getPropertiesManager()
        ->persistence()
        .get_aeDefaultMaxNumSeriesInFindResult()
        .get()
        .aeDefaultMaxNumSeriesInFindResult;
}

unsigned int SomiAES::get_aeDefaultMaxNumImagesInFindResult(void) const
{
    return getPropertiesManager()
        ->persistence()
        .get_aeDefaultMaxNumImagesInFindResult()
        .get()
        .aeDefaultMaxNumImagesInFindResult;
}

unsigned int SomiAES::get_aeDefaultMaxNumOrdersInFindResult(void) const
{
    return getPropertiesManager()
        ->persistence()
        .get_aeDefaultMaxNumOrdersInFindResult()
        .get()
        .aeDefaultMaxNumOrdersInFindResult;
}

bool SomiAES::get_aeTCPNagleDelay(void) const
{
    return getPropertiesManager()->persistence().get_aeTCPNagleDelay().get().aeTCPNagleDelay;
}

unsigned int SomiAES::get_aeDefaultRemoteUnknownPort(void) const
{
    return getPropertiesManager()->persistence().get_aeDefaultRemoteUnknownPort().get().aeDefaultRemoteUnknownPort;
}

bool SomiAES::get_aeDefaultRemoteCMoveStoreSyntaxRenegotiation() const
{
    return getPropertiesManager()
               ->persistence()
               .get_aeDefaultRemoteCMoveStoreSyntaxNegotiation()
               .get()
               .aeDefaultRemoteCMoveStoreSyntaxNegotiation
        == somi::props::AeDefaultRemoteCMoveStoreSyntaxNegotiationProp::AeDefaultRemoteCMoveStoreSyntaxNegotiation::
            kRenegotiate;
}

#ifndef AES_ONLY_REMOTES
void SomiAES::enableServices([[maybe_unused]] bool value)
{
    /*
        if (m_local_aes)
            m_local_aes->enableService(value);
    */
}
#endif
