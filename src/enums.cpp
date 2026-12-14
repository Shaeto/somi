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

#include <somi/enums.h>
#include <somi/utils/utils.h>
#include <strings.h>
#include <string>

enum_SomiStorageCommitMode str_to_SomiStorageCommitMode(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "disabled"))
    {
        return DECM_disabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "sync"))
    {
        return DECM_sync;
    }
    else if (!STRCOMPARE_NOCASE(str, "async"))
    {
        return DECM_async;
    }
    return DECM_sync;
}

std::string SomiStorageCommitMode_to_str(enum_SomiStorageCommitMode value)
{
    switch (value)
    {
        case DECM_sync:
            return "sync";
        case DECM_async:
            return "async";
        case DECM_disabled:
            [[fallthrough]];
        default:
            return "sync";
    }
}

enum_aeclAccessMode str_to_aeclAccessMode(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "noAccess"))
    {
        return AC_noAccess;
    }
    else if (!STRCOMPARE_NOCASE(str, "readOnly"))
    {
        return AC_readOnly;
    }
    else if (!STRCOMPARE_NOCASE(str, "writeOnly"))
    {
        return AC_writeOnly;
    }
    else if (!STRCOMPARE_NOCASE(str, "readWrite"))
    {
        return AC_readWrite;
    }
    return AC_unknown;
}

std::string aeclAccessMode_to_str(enum_aeclAccessMode value)
{
    switch (value)
    {
        case AC_noAccess:
            return "noAccess";
        case AC_readOnly:
            return "readOnly";
        case AC_writeOnly:
            return "writeOnly";
        case AC_readWrite:
            return "readWrite";
        case AC_unknown:
            [[fallthrough]];
        default:
            return "";
    }
}

enum_regUnknownModalityMode str_to_regUnknownModalityMode(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "disabled") || !STRCOMPARE_NOCASE(str, "false"))
    {
        return rumDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "AeAndAddr") || !STRCOMPARE_NOCASE(str, "true"))
    {
        return rumAeAndAddr;
    }
    else if (!STRCOMPARE_NOCASE(str, "AeOnly"))
    {
        return rumAeOnly;
    }
    return rumDisabled;
}

std::string regUnknownModalityMode_to_str(enum_regUnknownModalityMode value)
{
    switch (value)
    {
        case rumDisabled:
            return "disabled";
        case rumAeOnly:
            return "AeOnly";
        case rumAeAndAddr:
            return "AeAndAddr";
    }
    return "";
}

enum_priorReqType str_to_priorReqType(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "prtGetMove"))
    {
        return prtGetMove;
    }
    else if (!STRCOMPARE_NOCASE(str, "prtGetOnly"))
    {
        return prtGetOnly;
    }
    else if (!STRCOMPARE_NOCASE(str, "prtMoveOnly"))
    {
        return prtMoveOnly;
    }

    return prtGetMove;
}

std::string priorReqType_to_str(enum_priorReqType value)
{
    switch (value)
    {
        case prtGetMove:
            return "prtGetMove";
        case prtGetOnly:
            return "prtGetOnly";
        case prtMoveOnly:
            return "prtMoveOnly";
    }
    return "prtGetMove";
}

enum_priorType str_to_priorType(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "priorTriggerNewStudy"))
    {
        return priorTriggerNewStudy;
    }
    else if (!STRCOMPARE_NOCASE(str, "priorTriggerSchedule"))
    {
        return priorTriggerSchedule;
    }

    return priorTriggerNewStudy;
}

std::string priorType_to_str(enum_priorType value)
{
    switch (value)
    {
        case priorTriggerNewStudy:
            return "priorTriggerNewStudy";
        case priorTriggerSchedule:
            return "priorTriggerSchedule";
    }
    return "priorTriggerNewStudy";
}

enum_routeSubject str_to_routeSubject(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "rsubjImage"))
    {
        return rsubjImage;
    }
    else if (!STRCOMPARE_NOCASE(str, "rsubjSeries"))
    {
        return rsubjSeries;
    }
    else if (!STRCOMPARE_NOCASE(str, "rsubjStudy"))
    {
        return rsubjStudy;
    }
    return rsubjStudy;
}

std::string routeSubject_to_str(enum_routeSubject value)
{
    switch (value)
    {
        case rsubjImage:
            return "rsubjImage";
        case rsubjSeries:
            return "rsubjSeries";
        case rsubjStudy:
            return "rsubjStudy";
    }
    return "rsubjStudy";
}

enum_routeType str_to_routeType(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "rtypeStandard"))
    {
        return rtypeStandard;
    }
    else if (!STRCOMPARE_NOCASE(str, "rtypePoolFailover"))
    {
        return rtypePoolFailover;
    }
    else if (!STRCOMPARE_NOCASE(str, "rtypePoolLoadBalancer"))
    {
        return rtypePoolLoadBalancer;
    }
    return rtypeStandard;
}

std::string routeType_to_str(enum_routeType value)
{
    switch (value)
    {
        case rtypeStandard:
            return "rtypeStandard";
        case rtypePoolFailover:
            return "rtypePoolFailover";
        case rtypePoolLoadBalancer:
            return "rtypePoolLoadBalancer";
    }
    return "rtypeStandard";
}

enum_proxyCFind str_to_proxyCFind(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "pcfindDisabled"))
    {
        return pcfindDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "pcfindTransparent2"))
    {
        return pcfindTransparent;
    }
    else if (!STRCOMPARE_NOCASE(str, "pcfindTransparent"))
    {
        return pcfindCached;
    }
    else if (!STRCOMPARE_NOCASE(str, "pcfindCached"))
    {
        return pcfindCached;
    }
    return pcfindDisabled;
}

std::string proxyCFind_to_str(enum_proxyCFind value)
{
    switch (value)
    {
        case pcfindDisabled:
            return "pcfindDisabled";
        case pcfindTransparent:
            return "pcfindTransparent2";
        case pcfindCached:
            return "pcfindCached";
    }
    return "pcfindDisabled";
}

enum_proxyWorklist str_to_proxyWorklist(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "pwlstDisabled"))
    {
        return pwlstDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "pwlstTransparent"))
    {
        return pwlstTransparent;
    }
    else if (!STRCOMPARE_NOCASE(str, "pwlstCached"))
    {
        return pwlstCached;
    }
    return pwlstDisabled;
}

std::string proxyWorklist_to_str(enum_proxyWorklist value)
{
    switch (value)
    {
        case pwlstDisabled:
            return "pwlstDisabled";
        case pwlstTransparent:
            return "pwlstTransparent";
        case pwlstCached:
            return "pwlstCached";
    }
    return "pwlstDisabled";
}

enum_proxyRetrieve str_to_proxyRetrieve(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "pretrDisabled"))
    {
        return pretrDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "pretrTransparent"))
    {
        return pretrTransparent;
    }
    else if (!STRCOMPARE_NOCASE(str, "pretrCached"))
    {
        return pretrCached;
    }
    return pretrDisabled;
}

std::string proxyRetrieve_to_str(enum_proxyRetrieve value)
{
    switch (value)
    {
        case pretrDisabled:
            return "pretrDisabled";
        case pretrTransparent:
            return "pretrTransparent";
        case pretrCached:
            return "pretrCached";
    }
    return "pretrDisabled";
}

enum_resource_t str_to_resourceType(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "unknown"))
    {
        return ert_unknown;
    }
    else if (!STRCOMPARE_NOCASE(str, "dicom"))
    {
        return ert_dicom;
    }
    else if (!STRCOMPARE_NOCASE(str, "gch"))
    {
        return ert_gch;
    }
    else if (!STRCOMPARE_NOCASE(str, "dcse"))
    {
        return ert_dcse;
    }
    else if (!STRCOMPARE_NOCASE(str, "s3"))
    {
        return ert_s3;
    }
    else if (!STRCOMPARE_NOCASE(str, "yandex"))
    {
        return ert_yandex;
    }
    else if (!STRCOMPARE_NOCASE(str, "dicomweb"))
    {
        return ert_dicomweb;
    }
    return ert_unknown;
}

std::string resourceType_to_str(enum_resource_t value)
{
    switch (value)
    {
        case ert_dicom:
            return "dicom";
        case ert_gch:
            return "gch";
        case ert_dcse:
            return "dcse";
        case ert_s3:
            return "s3";
        case ert_yandex:
            return "yandex";
        case ert_dicomweb:
            return "dicomweb";
        default:
            break;
    }
    return "unknown";
}

enum_routeBalancing str_to_routeBalancing(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "balancingDisabled"))
    {
        return balancingDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "balancingLevel1"))
    {
        return balancingLevel1;
    }
    return balancingDisabled;
}

std::string routeBalancing_to_str(enum_routeBalancing value)
{
    switch (value)
    {
        case balancingDisabled:
            return "balancingDisabled";
        case balancingLevel1:
            return "balancingLevel1";
    }
    return "balancingDisabled";
}

enum_routeDuplicates str_to_routeDuplicates(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "rdupDisabled"))
    {
        return rdupDisabled;
    }
    else if (!STRCOMPARE_NOCASE(str, "rdupOnlyDups"))
    {
        return rdupOnlyDups;
    }
    else if (!STRCOMPARE_NOCASE(str, "rdupAll"))
    {
        return rdupAll;
    }
    return rdupDisabled;
}

std::string routeDuplicates_to_str(enum_routeDuplicates value)
{
    switch (value)
    {
        case rdupDisabled:
            return "rdupDisabled";
        case rdupOnlyDups:
            return "rdupOnlyDups";
        case rdupAll:
            return "rdupAll";
    }
    return "rdupDisabled";
}

std::string routeStatus_to_str(unsigned int value)
{
    switch (value)
    {
        case 0:
            return "no";
        case 1:
            return "in prog";
        case 2:
            return "fully";
        case 3:
            return "partially";
        case 4:
            return "failed";
    }
    return "unknown";
}

enum_storageUnroutedStudyMode str_to_storageUnroutedStudyMode(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "default"))
    {
        return usm_default;
    }
    else if (!STRCOMPARE_NOCASE(str, "hold"))
    {
        return usm_hold;
    }
    return usm_default;
}

std::string storageUnroutedStudyMode_to_str(enum_storageUnroutedStudyMode value)
{
    switch (value)
    {
        case usm_default:
            return "default";
        case usm_hold:
            return "hold";
    }
    return "default";
}
