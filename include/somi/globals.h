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

#ifndef NSSOMI_GLOBALS_H
#define NSSOMI_GLOBALS_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <somi/config.h>

#include <dcmtk/ofstd/ofstring.h>
#include <somi/global_path.h>
#include <somi/global_logfactory.h>
#include <somi/enums.h>

#include <semaphore>

class SomiResourceAccessLogger;
// class deConfigManager;

class SomiDataProcessor;
class SomiStorageManager;
class SomiRouteManager;
class SomiAES;
class SomiHL7;

namespace somi
{

namespace incoming
{
class CallManager;
}

namespace dicom
{
class RequestReceiver;
class RequestHandler;
class HostMonitor;
class RoutingQueue;
}

namespace hl7
{
class RequestReceiver;
class RequestHandler;
}

namespace automation
{
class Manager;
}

}

class SomiProxyManager;

class SomiStatKeyManager;
class deMappingManager;

class SomiPriorManager;
class SomiPriorRequestManager;
class SomiProxyRequestManager;

class SomiDicomStudyPullerRequestManager;

class SomiAeSOPClassManager;

class deModParamManager;

class SomiIPCMessenger;

class deXdsiLocalSourceManager;
class deXdsLocalRepositoryManager;
class deXdsRemoteRegistryManager;

class SomiCommitReportQueue;

class SomiDcmNEventReportListManager;

class SomiVNA;
class SomiStudyCompressor;

#ifdef _MSC_VER
bool GlobalInit(bool validate_storage, bool debug_mode, int ipc_port);
#else
bool GlobalInit(bool validate_storage, bool debug_mode, int ipc_port, std::string ipc_unix_socket);
#endif
bool GlobalFree();

SomiResourceAccessLogger* getAccessLogger();
SomiDataProcessor* getDataProcessor();
somi::dicom::HostMonitor* getHostMonitor();
somi::automation::Manager* getAutomationManager();
SomiAES* getAES();

SomiStorageManager* getStorageManager();
SomiRouteManager* getRouteManager();

somi::dicom::RequestReceiver* getDicomServiceManager();
somi::dicom::RequestHandler* getDicomRequestHandlerManager();

somi::hl7::RequestReceiver* getHL7TCPServiceManager();
somi::hl7::RequestHandler* getHL7RequestHandlerManager();
SomiHL7* getHL7();

somi::dicom::RoutingQueue* getQueueManager();

SomiStatKeyManager* getStatKeyManager();

deMappingManager* getMappingManager();

SomiPriorManager* getPriorManager();
SomiPriorRequestManager* getPriorRequestManager();

SomiDicomStudyPullerRequestManager* getDicomStudyPullerRequestManager();

SomiAeSOPClassManager* getSOPClassManager();

SomiProxyManager* getProxyManager();
SomiProxyRequestManager* getProxyRequestManager();

deModParamManager* getModParamManager();

SomiIPCMessenger* getIPCMessenger();

deXdsiLocalSourceManager* getXdsiLocalSourceManager();
deXdsLocalRepositoryManager* getXdsLocalRepositoryManager();
deXdsRemoteRegistryManager* getXdsRemoteRegistryManager();

SomiCommitReportQueue* getCommitReportQueue();

SomiDcmNEventReportListManager* getDicomEventManager();

/*
const std::string & getBasePath();
const std::string & getWorkPath();
const std::string & getStoragesPath();
const std::string & getDBPath();
const std::string & getConfPath();
const std::string & getLogsPath();
const std::string & getCertsPath();
const std::string & getSharedDataPath();
const std::string & getRunTmpPath();*/

std::binary_semaphore& getMainLoopSemaphore();

SomiVNA* getVNA();

SomiStudyCompressor* getCompressor();

unsigned int getTimeoutUpperLimit();

namespace somi
{
namespace access
{
class AuthorisationManager;
class CertificateManager;
}
}

somi::access::AuthorisationManager* getAuthorisationManager();

somi::access::CertificateManager* getCertificateManager();

somi::incoming::CallManager* getIncomingCallManager();

#endif  /// NSSOMI_GLOBALS_H