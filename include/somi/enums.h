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

#ifndef NSSOMI_ENUMS_H
#define NSSOMI_ENUMS_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/ofstd/ofstring.h>

enum enum_SomiStorageCommitMode
{
    DECM_disabled = 0,
    DECM_sync = 1,
    DECM_async = 2
};

enum enum_somiTruth
{
    unknown_truth = 0,
    _true = 1,
    _false = 2
};

enum enum_aeclAccessMode
{
    AC_unknown = -1,
    AC_noAccess = 0,
    AC_readOnly = 1,
    AC_writeOnly = 2,
    AC_readWrite = 3
};

enum enum_regUnknownModalityMode
{
    rumAeOnly = 0,
    rumAeAndAddr = 1,
    rumDisabled = 2
};

enum enum_priorReqType
{
    prtGetMove = 1,
    prtGetOnly = 2,
    prtMoveOnly = 3
};

enum enum_priorType
{
    priorTriggerNewStudy = 1,
    priorTriggerSchedule = 2
};

enum enum_routeType
{
    rtypeStandard = 1,
    rtypePoolFailover = 2,
    rtypePoolLoadBalancer = 3
};

enum enum_routeSubject
{
    rsubjImage = 1,
    rsubjSeries = 2,
    rsubjStudy = 3
};

enum enum_proxyCFind
{
    pcfindDisabled = 1,
    pcfindTransparent = 2,
    pcfindCached = 3
};

enum enum_proxyWorklist
{
    pwlstDisabled = 1,
    pwlstTransparent = 2,
    pwlstCached = 3
};

enum enum_proxyRetrieve
{
    pretrDisabled = 1,
    pretrTransparent = 2,
    pretrCached = 3
};

enum enum_routeBalancing
{
    balancingDisabled = 0,
    balancingLevel1 = 1
};

enum enum_routeDuplicates
{
    rdupDisabled = 0,
    rdupOnlyDups = 1,
    rdupAll = 2
};

/** query models
 */
enum DB_QUERY_CLASS
{
    /// patient root Q/R model
    PATIENT_ROOT,
    /// study root Q/R model
    STUDY_ROOT,
    /// patient/study only Q/R model
    PATIENT_STUDY
};

/** enumeration describing the levels of the DICOM Q/R information model
 */
enum DE_QUERY_LEVEL
{
    // DICOM Q/R worklist level
    WORKLIST_LEVEL,
    /// DICOM Q/R patient level
    PATIENT_LEVEL,
    /// DICOM Q/R study level
    STUDY_LEVEL,
    /// DICOM Q/R series level
    SERIE_LEVEL,
    /// DICOM Q/R instance level
    IMAGE_LEVEL
};

enum enum_resource_t
{
    ert_unknown = -1,
    ert_dicom = 1,
    ert_gch = 2,
    ert_dcse = 3,
    ert_s3 = 4,
    ert_yandex = 5,
    ert_dicomweb = 6,
    ert_last
};

enum enum_storageUnroutedStudyMode
{
    usm_default = 0,
    usm_hold = 1
};

enum_resource_t str_to_resourceType(const char* str);
std::string resourceType_to_str(enum_resource_t value);

enum_regUnknownModalityMode str_to_regUnknownModalityMode(const char* str);
std::string regUnknownModalityMode_to_str(enum_regUnknownModalityMode value);

enum_aeclAccessMode str_to_aeclAccessMode(const char* str);
std::string aeclAccessMode_to_str(enum_aeclAccessMode value);

enum_SomiStorageCommitMode str_to_SomiStorageCommitMode(const char* str);
std::string SomiStorageCommitMode_to_str(enum_SomiStorageCommitMode value);

enum_somiTruth str_to_somiTruth(const char* str);
std::string somiTruth_to_str(enum_somiTruth value);

enum_priorType str_to_priorType(const char* str);
std::string priorType_to_str(enum_priorType value);

enum_priorReqType str_to_priorReqType(const char* str);
std::string priorReqType_to_str(enum_priorReqType value);

enum_routeType str_to_routeType(const char* str);
std::string routeType_to_str(enum_routeType value);

enum_routeSubject str_to_routeSubject(const char* str);
std::string routeSubject_to_str(enum_routeSubject value);

enum_proxyCFind str_to_proxyCFind(const char* str);
std::string proxyCFind_to_str(enum_proxyCFind value);

enum_proxyWorklist str_to_proxyWorklist(const char* str);
std::string proxyWorklist_to_str(enum_proxyWorklist value);

enum_proxyRetrieve str_to_proxyRetrieve(const char* str);
std::string proxyRetrieve_to_str(enum_proxyRetrieve value);

enum_routeBalancing str_to_routeBalancing(const char* str);
std::string routeBalancing_to_str(enum_routeBalancing value);

enum_routeDuplicates str_to_routeDuplicates(const char* str);
std::string routeDuplicates_to_str(enum_routeDuplicates value);

std::string routeStatus_to_str(unsigned int value);

enum_storageUnroutedStudyMode str_to_storageUnroutedStudyMode(const char* str);
std::string storageUnroutedStudyMode_to_str(enum_storageUnroutedStudyMode value);

#endif
