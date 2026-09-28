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

#include <somi/api/ups.h>
#include <somi/globals.h>
#include <somi/utils/strutil.h>
#include <somi/dataobj.h>
#include <somi/api/utils.h>
#include <somi/storages.h>
#include <somi/dcmqrdbs.h>
#include <somi/webapi/webiostream.h>
#include <somi/aes.h>
#include <dcmtk/dcmdata/dcjson.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/diutil.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <somi/dcmqrdba.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webstream.h>
#include <algorithm>
#include <cctype>
#include <memory>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

#define UPS_MULTIPART_BOUNDARY "SOMI_BOUNDARY"

namespace somi
{
namespace api
{

SomiWebUPShandler::SomiWebUPShandler() : m_scopes(somi::access::SCOPE_STUDY)
{
}

SomiWebUPShandler::~SomiWebUPShandler()
{
}

void SomiWebUPShandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebUPShandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("UPS API error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

static bool isDigits(const std::string& str)
{
    return std::all_of(str.begin(), str.end(), ::isxdigit);
}

// converts dicom web path like 00101002.00100020 to (0010,1002)[0].(0010,0020)
// or OtherPatientIDsSequence.00100020 to OtherPatientIDsSequence[0].(0010,0020)
static bool _ups_path_to_dicom(const std::string& dcmweb_path, std::string& dicom_path)
{
    std::vector<std::string> re = somi::strutil::split(dcmweb_path, ".");
    if (re.size() == 0)
        return false;

    dicom_path.clear();

    for (const auto& s : re)
    {
        if (dicom_path.length())
        {
            if (dicom_path.back() != ']')
                dicom_path += "[0]";
            dicom_path += ".";
        }
        if (s.length() == 8 && isDigits(s))
        {
            // ggggeeee
            dicom_path += "(" + s.substr(0, 4) + "," + s.substr(4, 4) + ")";
        }
        else
        {
            // something like PatientID ?
            // dicom names are beginning from the capital characters only
            if (!std::isupper(dcmweb_path.front()))
                return false;
            dicom_path += s;
        }
    }

    return true;
}

bool SomiWebUPShandler::makeDataset(const somi::web::HTTPRequest& req, DcmDataset& dset) const
{
    // указываем для своей приватной группы имя создателя
    if (dset.putAndInsertString(DcmTag(0x7D73, 0x0010, EVR_LO), "NS SOMI").bad())
        return false;

    // use some internal sugar to work with dicom paths
    somi::data::object mo(&dset);

    std::string str;
    if (!req.param("limit", str) || str.length() == 0)
    {
        // no limit
        mo.setElement("SomiLimitFindResults", "0", EVR_UNKNOWN, true);
    }
    else
    {
        mo.setElement("SomiLimitFindResults", str, EVR_UNKNOWN, true);
    }

    if (!req.param("offset", str) || str.length() == 0)
    {
        // search from beginning
        mo.setElement("SomiFindOffsetPosition", "0", EVR_UNKNOWN, true);
    }
    else
    {
        mo.setElement("SomiFindOffsetPosition", str, EVR_UNKNOWN, true);
    }

    if (req.param("sorting", str) && str.length() != 0)
    {
        // normalize and push sorting parameters
        std::string sort_fields;
        std::vector<std::string> re = somi::strutil::split(str, ",");
        for (const auto& s : re)
        {
            size_t pos = s.find(':');
            if (pos == std::string::npos)
            {
                std::string _dicom_path;
                if (_ups_path_to_dicom(s, _dicom_path))
                {
                    if (sort_fields.length())
                        sort_fields += ";";
                    sort_fields += _dicom_path;
                }
            }
            else
            {
                std::string _dicom_path;
                if (_ups_path_to_dicom(s.substr(0, pos), _dicom_path))
                {
                    if (sort_fields.length())
                        sort_fields += ";";
                    sort_fields += _dicom_path + ":" + s.substr(pos + 1);
                }
            }
        }

        mo.setElement("SomiFindSortFields", sort_fields, EVR_UNKNOWN, true);
    }

    auto ifit = req.param().find("includefield");

    if (ifit != req.param().end())
    {
        for (const auto& jit : ifit->second)
        {
            std::vector<std::string> fields = somi::strutil::split(jit, ",");
            for (const auto& _path : fields)
            {
                std::string _dicom_path;
                if (_ups_path_to_dicom(_path, _dicom_path))
                {
                    mo.setElement(_dicom_path, "", EVR_UNKNOWN, true);
                }
            }
        }
    }

    for (const auto& it : req.param())
    {
        std::string _dicom_path;
        if (_ups_path_to_dicom(it.first, _dicom_path))
        {
            for (const auto& jit : it.second)
            {
                mo.setElement(_dicom_path, jit, EVR_UNKNOWN, true);
                // add support for pseudo VM ?
                break;
            }
        }
    }
    return true;
}

bool SomiWebUPShandler::waGet(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    bool can_accept_json = req.accept("application/json", {});
    bool can_accept_dicom_json = req.accept("application/dicom+json", {});
    bool can_accept_xml = req.accept("multipart/related", { { "type", "application/dicom+xml" } });

    if (!can_accept_json && !can_accept_dicom_json && !can_accept_xml)
    {
        std::string client_accept = req.header("accept");
        if (client_accept.empty())
        {
            can_accept_dicom_json = true;
        }
        else
        {
            reportError(rsp,
                400,
                "please specify header with 'Accept: multipart/related; type=application/dicom+xml' or 'Accept: application/json' or 'Accept: application/dicom+json', we got this "
                    + req.header("accept"));
            return true;
        }
    }

    bool asJson = true;
    std::string doc_container_type, doc_content_type;

    if (can_accept_dicom_json)
    {
        doc_container_type = "json";
        doc_content_type = "application/dicom+json; charset=utf-8";
    }
    else if (can_accept_json)
    {
        doc_container_type = "json";
        doc_content_type = "application/json; charset=utf-8";
    }
    else
    {
        doc_container_type = "multipart/related";
        doc_content_type = "application/dicom+xml";
        asJson = false;
    }

    std::string doc_charset = "ISO_IR 192";

    _somiVLOG_INFO(
        "Use [%s : %s : %s] output stream", doc_container_type.c_str(), doc_content_type.c_str(), doc_charset.c_str());

    DcmDataset dset;
    somi::data::object mo(&dset);

    if (makeDataset(req, dset))
    {
        std::string storage_name;
        if (!req.param("storage", storage_name) || storage_name.length() == 0)
        {
            storage_name = DEFAULT_STORAGE_NAME;
        }

        _somiVLOG_DEBUG("UPS-RS storage (%s) search dataset: %s", storage_name.c_str(), mo.toString().c_str());

        auto storage = getStorageManager()->getStorageByName(storage_name);
        if (storage)
        {
            std::unique_ptr<DcmQueryRetrieveDatabaseHandle> db(
                getStorageManager()->createDbHandler(storage_name, somi::net::DicomSession()));
            if (db)
            {
                DcmQueryRetrieveDatabaseStatus dbStatus(STATUS_FIND_Pending_MatchesAreContinuing);
                OFCondition cond = db->startWorklistRequest(UID_FINDModalityWorklistInformationModel,
                    dset,
                    &dbStatus,
                    getAES()->get_aeDefaultMaxNumOrdersInFindResult());

                if (cond.bad())
                {
                    _somiVLOG_ERR("findSCP: Database: startFindRequest Failed (%s):", DU_cfindStatusString(dbStatus.status()));

                    _somiVLOG_ERR("Cannot open database, storage: %s", storage_name.c_str());
                    reportError(rsp, 500, DU_cfindStatusString(dbStatus.status()));
                }
                else
                {
                    rsp.status_code(200);

                    std::shared_ptr<somi::web::DocumentOutputStream> doc_strm
                        = rsp.begin_document_transfer(doc_container_type, doc_content_type);
                    if (!doc_strm)
                    {
                        _somiVLOG_ERR(
                            "Failed to open document stream [%s : %s]", doc_container_type.c_str(), doc_content_type.c_str());
                        rsp.reportInternalError();
                        return true;
                    }
                    int responseCount = 0;
                    while (DICOM_PENDING_STATUS(dbStatus.status()))
                    {
                        DcmDataset* responseIdentifiers = nullptr;

                        cond = db->nextWorklistResponse(&responseIdentifiers, &dbStatus);
                        std::unique_ptr<DcmDataset> rid(responseIdentifiers);
                        if (cond.bad())
                        {
                            _somiVLOG_ERR(
                                "findSCP: Database: nextFindResponse Failed (%s):", DU_cfindStatusString(dbStatus.status()));
                        }
                        else
                        {
                            if (DICOM_PENDING_STATUS(dbStatus.status()) && (rid != nullptr))
                            {
                                if (!doc_strm->begin_document("Document", doc_content_type))
                                {
                                    _somiVLOG_ERR("Failed to start new document [%s : %s]",
                                        doc_container_type.c_str(),
                                        doc_content_type.c_str());
                                    rsp.reportInternalError();
                                    return true;
                                }

                                // CS
                                if (doc_charset.length())
                                {
                                    std::string charset;

                                    rid->findAndGetOFStringArray(DCM_SpecificCharacterSet, charset);
                                    if (charset.empty())
                                        charset = "ISO_IR 100";  // should be moved to the api config

                                    if (charset != doc_charset)
                                    {
                                        OFCondition conv_result
                                            = rid->convertCharacterSet(charset, doc_charset, DCMTypes::CF_discardIllegal, true);
                                        if (conv_result.good())
                                        {
                                            _somiVLOG_INFO("Response dataset converted from '%s' to '%s' character set",
                                                charset.c_str(),
                                                doc_charset.c_str());
                                        }
                                        else
                                        {
                                            _somiVLOG_WARN("Failed to change response character set from '%s' to '%s': %s",
                                                charset.c_str(),
                                                doc_charset.c_str(),
                                                conv_result.text());
                                        }
                                    }
                                }

                                if (asJson)
                                {
                                    // json document
                                    somi::web::OStream ost(doc_strm);
                                    DcmJsonFormatCompact format(false);
                                    format.setJsonExtensionEnabled(true);

                                    cond = rid->writeJsonExt(ost, format, true, false);
                                    if (cond.bad())
                                    {
                                        _somiVLOG_WARN("Failed to stream document: %s", cond.text());
                                    }
                                }
                                else
                                {
                                    // xml document
                                    somi::web::OStream ost(doc_strm);
                                    cond = rid->writeXML(ost, DCMTypes::XF_useNativeModel | DCMTypes::XF_smallEncodeBase64);
                                    if (cond.bad())
                                    {
                                        _somiVLOG_WARN("Failed to stream document: %s", cond.text());
                                    }
                                }
                                doc_strm->end_document();
                                responseCount++;
                            }

                            if (infoLevelVerbosity())
                            {
                                _somiVLOG_INFO(
                                    "UPS-RS Response %d [status: %s]", responseCount, DU_cfindStatusString(dbStatus.status()));

                                std::string temp_str;

                                if (DICOM_PENDING_STATUS(dbStatus.status()) && (responseIdentifiers != NULL))
                                {
                                    std::stringstream stream;
                                    stream << "UPS-RS Response Identifiers: ";
                                    stream << DcmObject::PrintHelper(*responseIdentifiers, DCMTypes::PF_shortenLongTagValues);
                                    temp_str += stream.str();
                                }
                                if (dbStatus.getStatusDetail())
                                {
                                    std::stringstream stream;
                                    stream << "Status detail: ";
                                    stream << DcmObject::PrintHelper(
                                        *dbStatus.getStatusDetail(), DCMTypes::PF_shortenLongTagValues);
                                    temp_str += stream.str();
                                }

                                if (temp_str.length())
                                {
                                    _somiLOG_INFO(temp_str);
                                }
                            }
                        }
                    }
                    doc_strm->finish();
                }
            }
            else
            {
                _somiVLOG_ERR("Cannot open database, storage: %s", storage_name.c_str());
                rsp.reportInternalError();
            }
        }
        else
        {
            _somiVLOG_ERR("Storage %s not Found", storage_name.c_str());
            rsp.reportNotFound();
        }
    }
    else
    {
        _somiLOG_ERR("failed to build the dicom dataset");
        rsp.reportNotFound();
    }

    return true;
}

}
}