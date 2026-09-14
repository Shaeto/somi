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

#include <somi/dicom/error.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/error.h>

makeOFConditionConst(EC_WaitingForCommitmentData, OFM_somidicom, 1000, OF_error, "Operation will be completed later");
makeOFConditionConst(EC_InvalidCredentials, OFM_somidicom, 1001, OF_error, "Invalid credentials");
makeOFConditionConst(EC_HTTPerror, OFM_somidicom, 1002, OF_error, "HTTP transport error");
makeOFConditionConst(EC_Bucketerror, OFM_somidicom, 1003, OF_error, "Could not create bucket or storage");
makeOFConditionConst(EC_Uploaderror, OFM_somidicom, 1004, OF_error, "Could not upload data object");
makeOFConditionConst(EC_Loadpayloaderror, OFM_somidicom, 1005, OF_error, "Could not create payload");
makeOFConditionConst(EC_AddZipHeaderFailed, OFM_somidicom, 1006, OF_error, "Can't add zip header");
makeOFConditionConst(EC_AddZipBodyFailed, OFM_somidicom, 1007, OF_error, "Can't add zip body");
makeOFConditionConst(EC_AddZipFooterFailed, OFM_somidicom, 1008, OF_error, "Can't add zip footer");
makeOFConditionConst(EC_AddCentralDirectoryFailed, OFM_somidicom, 1009, OF_error, "Can't add central directory");
makeOFConditionConst(EC_ReadCentralDirectoryFailed, OFM_somidicom, 1010, OF_error, "Can't read central directory");
makeOFConditionConst(EC_InvalidZipFileName, OFM_somidicom, 1011, OF_error, "Invalid zip file name");
makeOFConditionConst(EC_InvalidZipEntryPath, OFM_somidicom, 1012, OF_error, "Invalid entry path in zip archive");
makeOFConditionConst(EC_ReadZipEntryFailed, OFM_somidicom, 1013, OF_error, "Can't read zip entry");
makeOFConditionConst(
    EC_DirectoryIsNotOnMountedFileSystem, OFM_somidicom, 1014, OF_error, "Directory is not on mounted file system");
makeOFConditionConst(EC_CantSeek, OFM_somidicom, 1015, OF_error, "Can't seek in file");
makeOFConditionConst(EC_CantWriteToFile, OFM_somidicom, 1016, OF_error, "Can't write to file");
makeOFConditionConst(EC_CantReadFromFile, OFM_somidicom, 1017, OF_error, "Can't read from file");
makeOFConditionConst(EC_CantStat, OFM_somidicom, 1018, OF_error, "Can't stat file");
makeOFConditionConst(EC_FileNotFound, OFM_somidicom, 1019, OF_error, "File not found");
makeOFConditionConst(EC_CantCreateDirectory, OFM_somidicom, 1020, OF_error, "Can't create directory");
makeOFConditionConst(EC_FileIsNotOpened, OFM_somidicom, 1021, OF_error, "File is not opened");
makeOFConditionConst(EC_EOF, OFM_somidicom, 1022, OF_error, "End of file");
makeOFConditionConst(EC_CantOpenFileForR, OFM_somidicom, 1023, OF_error, "Can't open file for reading");
makeOFConditionConst(EC_CantOpenFileForW, OFM_somidicom, 1024, OF_error, "Can't open or create file for writing");
makeOFConditionConst(EC_CantOpenFileForRW, OFM_somidicom, 1025, OF_error, "Can't open or create file for reading-writing");
makeOFConditionConst(EC_CommitError, OFM_somidicom, 1026, OF_error, "Commit error");
makeOFConditionConst(EC_UnsupportedScheme, OFM_somidicom, 1027, OF_error, "Unsupported scheme");
makeOFConditionConst(EC_IncompatibleScheme, OFM_somidicom, 1028, OF_error, "Incompatible scheme");
makeOFConditionConst(EC_PathParserError, OFM_somidicom, 1029, OF_error, "Path parser error");
makeOFConditionConst(EC_CantDeleteDirectory, OFM_somidicom, 1030, OF_error, "Can't delete directory");
makeOFConditionConst(EC_CantDeleteFile, OFM_somidicom, 1031, OF_error, "Can't delete file");
makeOFConditionConst(EC_CantCloseFile, OFM_somidicom, 1032, OF_error, "Can't close file");
makeOFConditionConst(EC_LockError, OFM_somidicom, 1033, OF_error, "Lock error");
makeOFConditionConst(EC_UnlockError, OFM_somidicom, 1034, OF_error, "Unlock error");
makeOFConditionConst(EC_AWSError, OFM_somidicom, 1035, OF_error, "AWS error");
makeOFConditionConst(EC_CurlError, OFM_somidicom, 1036, OF_error, "Curl error");
makeOFConditionConst(EC_CantCreateFile, OFM_somidicom, 1037, OF_error, "Can't create file");
makeOFConditionConst(EC_AccessCredentialsError, OFM_somidicom, 1038, OF_error, "Access credentials error");
makeOFConditionConst(EC_IntParseError, OFM_somidicom, 1039, OF_error, "Can't parse integer");
