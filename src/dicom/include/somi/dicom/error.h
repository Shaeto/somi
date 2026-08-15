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

#ifndef NSSOMI_DICOM_ERROR_H
#define NSSOMI_DICOM_ERROR_H

#include <somi/error.h>
#include <dcmtk/ofstd/ofcond.h>

struct OFConditionConst;

const unsigned short ESomiDicomCond_PathNodeParseError = 256;
const unsigned short ESomiDicomCond_DictionaryNotLoaded = 257;

/// @brief condition constant: still waiting for reply
extern const OFConditionConst EC_WaitingForCommitmentData;

/// @brief condition constant: Can't add zip header.
extern const OFConditionConst EC_AddZipHeaderFailed;

/// @brief condition constant: Can't add zip body.
extern const OFConditionConst EC_AddZipBodyFailed;

/// @brief condition constant: Can't add zip footer.
extern const OFConditionConst EC_AddZipFooterFailed;

/// @brief condition constant: Can't add central directory.
extern const OFConditionConst EC_AddCentralDirectoryFailed;

/// @brief condition constant: Can't read central directory.
extern const OFConditionConst EC_ReadCentralDirectoryFailed;

/// @brief condition constant: Invalid zip file name.
extern const OFConditionConst EC_InvalidZipFileName;

/// @brief condition constant: Invalid entry path in zip archive.
extern const OFConditionConst EC_InvalidZipEntryPath;

/// @brief condition constant: Can't read zip entry.
extern const OFConditionConst EC_ReadZipEntryFailed;

/// @brief condition constant: Directory is not on mounted file system
extern const OFConditionConst EC_DirectoryIsNotOnMountedFileSystem;

/// @brief condition constant: Can't open or create file for reading-writing
extern const OFConditionConst EC_CantOpenFileForRW;

/// @brief condition constant: Can't seek in file
extern const OFConditionConst EC_CantSeek;

/// @brief condition constant: Can't write to file
extern const OFConditionConst EC_CantWriteToFile;

/// @brief condition constant: Can't read from file
extern const OFConditionConst EC_CantReadFromFile;

/// @brief condition constant: Can't stat file
extern const OFConditionConst EC_CantStat;

/// @brief condition constant: File not found
extern const OFConditionConst EC_FileNotFound;

/// @brief condition constant: Can't create directory
extern const OFConditionConst EC_CantCreateDirectory;

/// @brief condition constant: File is not opened
extern const OFConditionConst EC_FileIsNotOpened;

/// @brief condition constant: End of file
extern const OFConditionConst EC_EOF;

/// @brief condition constant: Can't open file for reading
extern const OFConditionConst EC_CantOpenFileForR;

/// @brief condition constant: Can't open file for writing
extern const OFConditionConst EC_CantOpenFileForW;

/// @brief condition constant: Commit error
extern const OFConditionConst EC_CommitError;

/// @brief condition constant: Unsupported scheme
extern const OFConditionConst EC_UnsupportedScheme;

/// @brief condition constant: Incompatible scheme
extern const OFConditionConst EC_IncompatibleScheme;

/// @brief condition constant: Path parser error
extern const OFConditionConst EC_PathParserError;

/// @brief condition constant: Can't delete directory
extern const OFConditionConst EC_CantDeleteDirectory;

/// @brief condition constant: Can't delete file
extern const OFConditionConst EC_CantDeleteFile;

/// @brief condition constant: Can't close file
extern const OFConditionConst EC_CantCloseFile;

/// @brief condition constant: Lock error
extern const OFConditionConst EC_LockError;

/// @brief condition constant: Unlock error
extern const OFConditionConst EC_UnlockError;

/// @brief condition constant: Network error
extern const OFConditionConst EC_AWSError;

/// @brief condition constant: CURL error
extern const OFConditionConst EC_CurlError;

/// @brief condition constant: Can't create file
extern const OFConditionConst EC_CantCreateFile;

/// @brief condition constant: No or bad/wrong credentials
extern const OFConditionConst EC_AccessCredentialsError;

/// @brief condition constant: Can't parse integer
extern const OFConditionConst EC_IntParseError;

/// @brief condition constant: Can't upload data
extern const OFConditionConst EC_Uploaderror;

/// @brief condition constant: General HTTP error
extern const OFConditionConst EC_HTTPerror;

#endif
