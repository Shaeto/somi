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

#include <somi/api/rs.h>
#include <somi/utils/utils.h>
#include <somi/globals.h>
#include <somi/storages.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <somi/dataobj.h>
#include <somi/logfactory.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <exception>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "json/value.h"

namespace somi
{
namespace api
{

using namespace std::literals::string_view_literals;

void SomiWebRSHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebRSHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("storage RS error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

static std::string getStatusString(unsigned int status, const char* def = nullptr)
{
    switch (status)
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
    return !def ? "unknown" : def;
}

static std::string getHoldString(unsigned int hold)
{
    switch (hold)
    {
        case 0:
            return "no";
        case 1:
            return "hold";
        case 2:
            return "auto";
    }
    return std::to_string(hold);
}

static bool getStudyTracking(const SomiStorageStudy& study, Json::Value& rsp_json)
{
    std::unique_ptr<SomiStorageImage> imu = study.allocImage(true, "", true);
    if (!imu)
        return false;

    auto dsi = imu->getDSI();
    if (!dsi)
        return false;

    somi::data::object mo(dsi);

    Json::Value j;
    std::string temp_str;
    unsigned int num_series = 0;

    // .patient
    {
        j = Json::objectValue;
        // cppcheck-suppress-begin accessMoved
        if (mo.getElementAsString(temp_str, DCM_PatientName).good())
            j["name"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_PatientID).good())
            j["id"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_PatientBirthDate).good())
            j["dob"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_PatientBirthTime).good())
            j["tob"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_PatientAge).good())
            j["age"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_PatientSex).good())
            j["sex"] = std::move(temp_str);
        // cppcheck-suppress-end accessMoved

        rsp_json["patient"] = std::move(j);
    }

    // .study
    {
        j = Json::objectValue;

        // cppcheck-suppress-begin accessMoved
        if (mo.getElementAsString(temp_str, DCM_StudyID).good())
            j["id"] = std::move(temp_str);

        if (mo.getElementAsString(temp_str, DCM_AccessionNumber).good())
            j["accnum"] = std::move(temp_str);
        // cppcheck-suppress-end accessMoved

        rsp_json["study"] = std::move(j);
    }

    // .series
    {
        j = Json::arrayValue;

        study.getSeriesData(
            [&j, &num_series](const auto& uid, const auto& data)
            {
                Json::Value jj = Json::objectValue;

                jj["uid"] = uid;

                std::string str = data.findString(0x00080060, "");
                if (str.length())
                {
                    jj["modality"] = std::move(str);
                }
                str = data.findString(0x00080080, "");
                if (str.length())
                {
                    jj["institution"] = std::move(str);
                }
                str = data.findString(0x00081010, "");
                if (str.length())
                {
                    jj["station"] = std::move(str);
                }
                str = data.findString(0x00200011, "");
                if (str.length())
                {
                    jj["number"] = std::move(str);
                }
                num_series++;

                j.append(std::move(jj));
            },
            true);

        rsp_json["series"] = std::move(j);
    }

    // .objects
    {
        j = Json::arrayValue;

        study.getObjectReceiveInfo(
            [&j](const std::string& instance_uid, const std::string& series_uid, const auto& info)
            {
                Json::Value obj = Json::objectValue, obj_info = Json::arrayValue;

                obj["uid"] = instance_uid;
                obj["series_uid"] = series_uid;

                for (auto it = info.begin(); it != info.end(); it++)
                {
                    Json::Value i = Json::objectValue;

                    i["cid"] = std::to_string(it->cid);
                    i["sop"] = it->sop;
                    i["xfr"] = it->xfr;
                    i["t1"] = std::to_string(it->t1);
                    i["t2"] = std::to_string(it->t2);
                    i["t3"] = std::to_string(it->t3);
                    i["s1"] = std::to_string(it->s1);

                    obj_info.append(std::move(i));
                }
                obj["versions"] = std::move(obj_info);

                j.append(std::move(obj));
            });

        rsp_json["objects"] = std::move(j);
    }

    // .connections
    {
        j = Json::arrayValue;

        study.getConnectionInfo(
            [&j](uint64_t cid, const auto& info)
            {
                Json::Value obj = Json::objectValue;

                obj["cid"] = std::to_string(cid);
                obj["caller"] = info.caller;
                obj["callee"] = info.callee;
                obj["t1"] = std::to_string(info.t1);
                obj["t2"] = std::to_string(info.t2);

                j.append(std::move(obj));
            });

        rsp_json["connections"] = std::move(j);
    }

    // .state
    {
        unsigned long num_objects = study.getNumImages();
        j = Json::objectValue;
        j["completed"] = study.getCompleteStatus();
        j["routed"] = study.getRouteStatus();
        j["commited"] = study.getCommitStatus();
        j["onhold"] = study.isOnHold();
        j["dicom_size"] = study.getSize();
        j["num_series"] = num_series;
        j["num_objects"] = num_objects;
        j["created"] = epoch2local8601_str(static_cast<time_t>(study.getDateTimeCreated() / 1000));

        time_t temp_time = static_cast<time_t>(study.getDateTimeModified() / 1000);
        if (temp_time)
            j["modified"] = epoch2local8601_str(temp_time);

        temp_time = static_cast<time_t>(study.getDateTimeCompleted() / 1000);
        if (temp_time)
            j["completed_time"] = epoch2local8601_str(temp_time);

        rsp_json["state"] = std::move(j);
    }

    return true;
}

// internal API dispatchers
// HTTP POST - validate request path and route it to the called resource handler

bool SomiWebRSHandler::waGet([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    std::string storage_name = req.param("storage");
    std::string study_uid = req.param("study");
    std::string member = req.param("member");

    auto storage = getStorageManager()->getStorageByName(storage_name);
    if (!storage)
    {
        return reportError(rsp, 404, "storage [" + storage_name + "] not found");
    }

    SomiStorageStudy* study = storage->getStudy(study_uid, false);
    if (!study)
    {
        return reportError(rsp, 404, "Study [" + storage_name + ":" + study_uid + "] not found");
    }
    SomiStorageItemLocker lockStudy(study, false, false, true);

    Json::Value rsp_json;

    if (member.empty())
    {
        rsp_json["value"]["hold"] = getHoldString(study->isOnHold());
        rsp_json["value"]["routed"] = getStatusString(study->getRouteStatus());
        rsp_json["value"]["committed"] = getStatusString(study->getCommitStatus(), "no");
    }
    else if (member == "tracking"sv)
    {
        getStudyTracking(*study, rsp_json);
    }
    else if (member == "hold"sv)
    {
        rsp_json["value"] = getHoldString(study->isOnHold());
    }
    else if (member == "routed"sv)
    {
        rsp_json["value"] = getStatusString(study->getRouteStatus());
    }
    else if (member == "committed"sv)
    {
        rsp_json["value"] = getStatusString(study->getCommitStatus(), "no");
    }
    else
    {
        return reportError(rsp, 400, "Invalid member [" + member + "]");
    }

    rsp.status_code(200);
    return rsp.replyJson(rsp_json);
}

// internal API dispatchers
// HTTP POST - validate request path and route it to the called resource handler

bool SomiWebRSHandler::waPost([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    _somiVLOG_INFO("API RS POST - %s", req.uri().c_str());

    std::string storage_name = req.param("storage");
    std::string study_uid = req.param("study");
    std::string command = req.param("command");

    Json::Value req_json;

    try
    {
        req_json = req.json();
    }
    catch (const std::exception& /*e*/)
    {
        reportError(rsp, 400, "Failed to parse JSON data");
        return false;
    }

    if (command == "hold")
    {
        bool onHold;

        if (req_json.isMember("value") && req_json["value"].isBool())
        {
            onHold = req_json["value"].asBool();
        }
        else
        {
            return reportError(rsp, 400, "Invalid JSON data");
        }

        auto storage = getStorageManager()->getStorageByName(storage_name);
        if (!storage)
        {
            return reportError(rsp, 404, "storage [" + storage_name + "] not found");
        }

        if (onHold)
        {
            storage->askToHoldStudy(study_uid);
        }
        else
        {
            storage->askToUnholdStudy(study_uid);
        }
    }
    else if (command == "register")
    {
        auto storage = getStorageManager()->getStorageByName(storage_name);
        if (!storage)
        {
            return reportError(rsp, 404, "storage [" + storage_name + "] not found");
        }

        if (!storage->createStudyDbRecord(study_uid))
        {
            return reportError(rsp, 404, "failed to register study [" + storage_name + ":" + study_uid + "]");
        }
    }
    else
    {
        reportError(rsp, 400, "Unsupported member");
        return false;
    }

    rsp.status_code(204);  // No content code
    rsp.reply(""sv);

    return true;
}

}
}