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

#ifndef NSSOMI_ACTION_TRIGGER_H
#define NSSOMI_ACTION_TRIGGER_H

#include <string_view>

namespace somi
{

namespace action
{

using namespace std::literals::string_view_literals;

// incoming DICOM C-FIND request
constexpr std::string_view eventInDicomCmdCFindReq = "urn:somi:dicom:net:scp:cfind:request"sv;

// response on incoming DICOM C-FIND request
constexpr std::string_view eventInDicomCmdCFindRsp = "urn:somi:dicom:net:scp:cfind:response"sv;

// incoming C-FIND WORKLIST DICOM command
constexpr std::string_view eventInDicomCmdCFindWorklistReq = "urn:somi:dicom:net:scp:cfind:worklist:request"sv;

// response on incoming C-FIND WORKLIST DICOM command
constexpr std::string_view eventInDicomCmdCFindWorklistRsp = "urn:somi:dicom:net:scp:cfind:worklist:response"sv;

// incoming C-FIND UPS DICOM command
constexpr std::string_view eventInDicomCmdCFindUPSReq = "urn:somi:dicom:net:scp:cfind:ups:request"sv;

// response on incoming C-FIND UPS DICOM command
constexpr std::string_view eventInDicomCmdCFindUPSRsp = "urn:somi:dicom:net:scp:cfind:ups:response"sv;

// incoming C-MOVE DICOM command
constexpr std::string_view eventInDicomCmdCMoveReq = "urn:somi:dicom:net:scp:cmove:request"sv;

// outgoing data object in response on C-MOVE DICOM
constexpr std::string_view eventInDicomCmdCMoveObject = "urn:somi:dicom:net:scp:cmove:object"sv;

// incoming C-GET DICOM command
constexpr std::string_view eventInDicomCmdCGetReq = "urn:somi:dicom:net:scp:cget:request"sv;

// outgoing data object in response on C-MOVE DICOM
constexpr std::string_view eventInDicomCmdCGetObject = "urn:somi:dicom:net:scp:cget:object"sv;

// incoming new DICOM object
constexpr std::string_view eventInDicomCmdCStoreObject = "urn:somi:dicom:net:scp:cstore:object"sv;

// incoming new DICOM object
constexpr std::string_view eventInDicomStorageObject = "urn:somi:dicom:storage:object"sv;

// incoming duplicate (according to the target storage records) DICOM object
constexpr std::string_view eventInDicomStorageDupObject = "urn:somi:dicom:storage:duplicate:object"sv;

// incoming new DICOM study
constexpr std::string_view eventInDicomStorageStudy = "urn:somi:dicom:storage:study"sv;

// incoming duplicate (according to the target storage records) DICOM study
constexpr std::string_view eventInDicomStorageDupStudy = "urn:somi:dicom:storage:duplicate:study"sv;

// outgoing DICOM C-MOVE sub-association
constexpr std::string_view eventOutDicomCMoveSubAssociation = "urn:somi:dicom:net:scpscu:cmove:association"sv;

// outgoing DICOM object (C-STORE)
constexpr std::string_view eventOutDicomObject = "urn:somi:dicom:net:scu:cstore:object"sv;

// outgoing DICOM study
constexpr std::string_view eventOutDicomStudy = "urn:somi:dicom:net:scu:cstore:study"sv;

// DICOM study was successfully sent
constexpr std::string_view eventSentDicomStudy = "urn:somi:dicom:net:scu:sent:study"sv;

// incoming new HL7 message : Accept acknowledgment
constexpr std::string_view eventInHL7AcceptMessage = "urn:somi:hl7:net:scp:accept:message"sv;

// incoming new HL7 message : Application acknowledgment
constexpr std::string_view eventInHL7ProcessMessage = "urn:somi:hl7:net:scp:app:message"sv;

// outgoing HL7 Accept Acknowledgment Message
constexpr std::string_view eventInHL7AcceptAcknowledgment = "urn:somi:hl7:net:scp:accept:ack"sv;

// outgoing HL7 Application Acknowledgment Message
constexpr std::string_view eventInHL7ApplicationAcknowledgment = "urn:somi:hl7:net:scp:app:ack"sv;

// outgoing HL7 message
constexpr std::string_view eventOutHL7Message = "urn:somi:hl7:net:scu:message"sv;


}
}
#endif  // NSSOMI_ACTION_TRIGGER_H