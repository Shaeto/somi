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