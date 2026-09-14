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

#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/api/wado.h>
#include <somi/storages.h>
#include <somi/utils/strutil.h>
#include <somi/representation/dicomdoc.h>
#include <somi/representation/dicombulkdatadoc.h>
#include <somi/representation/dicommetadatadoc.h>
#include <somi/representation/dicomthumbnaildoc.h>
#include <somi/error.h>
#include <somi/utils/utils.h>
#include <somi/dicom/dcm2json.h>
#include <somi/webapi/webiostream.h>
#include <somi/webapi/webutils.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/auth/access.h>
#include <somi/logfactory.h>
#include <somi/representation/base.h>
#include <somi/representation/document.h>
#include <somi/representation/mimes.h>
#include <somi/representation/view.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webstream.h>
#include <algorithm>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

SomiStorageManager* getStorageManager();

#define WADO_MULTIPART_BOUNDARY "SOMI_BOUNDARY"

namespace somi
{
namespace api
{

SomiWebWADOhandler::SomiWebWADOhandler() : m_scopes(somi::access::SCOPE_STUDY), m_image_preferred_syntax(EXS_Unknown)
{
    //    m_image_preferred_syntax = EXS_JPEGLSLossless;
}

void SomiWebWADOhandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

SomiWebWADOhandler::~SomiWebWADOhandler()
{
}
// GET{ s } / studies / {study}	Retrieve entire study
// GET{ s } / studies / {study} / rendered	Retrieve rendered study
// GET{ s } / studies / {study} / series / {series}	Retrieve entire series
// GET{ s } / studies / {study} / series / {series} / rendered	Retrieve rendered series
// GET{ s } / studies / {study} / series / {series} / metadata	Retrieve series metadata
// GET{ s } / studies / {study} / series / {series} / instances / {instance}	Retrieve instance
// GET{ s } / studies / {study} / series / {series} / instances / {instance} / rendered	Retrieve rendered instance
// GET{ s } / studies / {study} / series / {series} / instances / {instance} / metadata	Retrieve instance metadata
// GET{ s } / studies / {study} / series / {series} / instances / {instance} / frames / {frames}	Retrieve frames in an
// instance GET{ s } / {bulkdataURIReference}	Retrieve bulk data

bool SomiWebWADOhandler::waGet(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    int64_t tStart = getTimeMilliseconds();

    _somiVLOG_DEBUG("GET START - [%s]", req.uri().c_str());

    int path_id = req.path_id();

    std::vector<somi::storage::ObjectInfo> list;

    OFCondition cond = select(req, rsp, list);

    if (cond.bad())
    {
        _somiVLOG_WARN("Failed to select resources: %s", cond.text());
        return true;
    }

    _somiVLOG_DEBUG(
        "GET DATA SELECTED, execution time : %d ms, [%s]", (int) (getTimeMilliseconds() - tStart), req.uri().c_str());

    switch (path_id)
    {
        case study_level:
        case series_level:
        case instance_level:
            cond = instances(req, rsp, list);
            break;
        case study_metadata_level:
        case series_metadata_level:
        case instance_metadata_level:
            cond = metadata(req, rsp, list);
            break;
        case study_rendered_level:
        case series_rendered_level:
        case instance_rendered_level:
        case frames_rendered_level:
            cond = rendered(req, rsp, list);
            break;
        case study_thumbnail_level:
        case series_thumbnail_level:
        case instance_thumbnail_level:
        case frames_thumbnail_level:
            cond = thumbnail(req, rsp, list);
            break;
        case study_bulkdata_level:
        case series_bulkdata_level:
        case instance_bulkdata_level:
            cond = bulkdata(req, rsp, list);
            break;
        case study_pixeldata_level:
        case series_pixeldata_level:
        case instance_pixeldata_level:
        case frames_pixeldata_level:
            cond = pixeldata(req, rsp, list);
            break;
        default:
            _somiVLOG_ERR("Unknown request level %d", path_id);
            rsp.reportInternalError();
    }

    if (cond.bad())
    {
        _somiVLOG_WARN("WADO-RS handler failed: %s", cond.text());
    }

    _somiVLOG_DEBUG("GET STOP, execution time : %d ms, [%s]", (int) (getTimeMilliseconds() - tStart), req.uri().c_str());

    return true;
}

OFCondition SomiWebWADOhandler::select(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, std::vector<somi::storage::ObjectInfo>& list)
{
    std::string storage_name;
    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    auto storage = getStorageManager()->getStorageByName(storage_name);
    if (!storage)
    {
        rsp.reportNotFound();
        return makeOFCondition(
            OFM_somiwapi, EWebAPICond_InstanceNotFound, OF_error, ("Storage " + storage_name + " not found").c_str());
    }

    std::string study_uid = req.param("studyuid");
    SomiStorageStudy* study = storage->getStudy(study_uid, false);
    if (!study)
    {
        rsp.reportNotFound();
        return makeOFCondition(OFM_somiwapi,
            EWebAPICond_InstanceNotFound,
            OF_error,
            ("Study " + storage_name + ":" + study_uid + " not found").c_str());
    }

    SomiStorageItemLocker lock(study, false, false, true);

    std::string series_uid;
    if (req.param("seriesuid", series_uid))
    {
        std::string instance_uid;

        if (req.param("instanceuid", instance_uid))
        {
            list.emplace_back(instance_uid, study->pathObject(instance_uid));
        }
        else
        {
            study->getListOfSeriesImages(series_uid, list);
        }
    }
    else
    {
        study->getListOfImages(list);
    }

    if (list.empty())
    {
        rsp.reportNotFound();
        return makeOFCondition(OFM_somiwapi,
            EWebAPICond_InstanceNotFound,
            OF_error,
            ("List of selected objects is empty for study " + storage_name + ":" + study_uid).c_str());
    }

    return EC_Normal;
}

OFCondition SomiWebWADOhandler::stream(std::string storage_name,
    std::string study_uid,
    const std::vector<somi::storage::ObjectInfo>& list,
    somi::web::HTTPResponse& rsp,
    std::string container_type,
    std::string content_type,
    const std::function<std::pair<OFCondition, std::unique_ptr<somi::repr::Document>>(DcmFileFormat&)>& fDocMaker)
{
    if (!fDocMaker)
        return EC_IllegalCall;

    auto storage = getStorageManager()->getStorageByName(storage_name);
    if (!storage)
    {
        rsp.reportNotFound();
        return makeOFCondition(
            OFM_somiwapi, EWebAPICond_InstanceNotFound, OF_error, ("Storage " + storage_name + " not found").c_str());
    }

    SomiStorageStudy* study = storage->getStudy(study_uid, false);
    if (!study)
    {
        rsp.reportNotFound();
        return makeOFCondition(OFM_somiwapi,
            EWebAPICond_InstanceNotFound,
            OF_error,
            ("Study " + storage_name + ":" + study_uid + " not found").c_str());
    }

    SomiStorageItemLocker lock(study, false, false, true);

    int stat_num_documents = 0, stat_num_parts = 0;
    std::shared_ptr<somi::web::DocumentOutputStream> docStrm;

    bool bAddStudyUID2name = false;
    if ((content_type.substr(0, 17) == "application/dicom") && (container_type == "application/zip"))
    {
        bAddStudyUID2name = true;
    }

    for (const auto& oi : list)
    {
        std::unique_ptr<SomiStorageImage> image = study->allocImage(false, oi.uid, true);
        if (!image)
        {
            // what todo ? can we skip it and continue to send other objects ?
            continue;
        }

        DcmFileFormat* obj = image->getDicom();
        if (!obj)
        {
            // what todo ? can we skip it and continue to send other objects ?
            continue;
        }
        std::unique_ptr<somi::repr::Document> document;

        auto docrc = fDocMaker(*obj);
        document = std::move(docrc.second);

        if (docrc.first.bad())
        {
            _somiVLOG_WARN("Failed to prepare instance %s:%s:%s", storage_name.c_str(), study_uid.c_str(), oi.uid.c_str());
            rsp.reportInternalError();
            return docrc.first;
        }

        int num_parts = document->parts();
        for (int i = 0; i < num_parts; i++)
        {
            try
            {
                auto writer = document->writer(i);
                if (!writer.second)
                {
                    // skip bad part and continue ?
                    _somiVLOG_WARN("Failed to get writer for part #%d (%d) of the instance %s:%s:%s",
                        i,
                        num_parts,
                        storage_name.c_str(),
                        study_uid.c_str(),
                        oi.uid.c_str());
                    continue;
                }

                if (!docStrm)
                {
                    std::string _content_type = content_type;
                    if (_content_type.empty())
                        _content_type = writer.first;

                    rsp.status_code(200);
                    if (container_type == "multipart/singlepart")
                    {
                        if (num_parts == 1 && list.size() == 1)
                        {
                            // allow downgrade to single part
                            docStrm = rsp.begin_document_transfer("simple", _content_type);
                        }
                        else
                        {
                            docStrm = rsp.begin_document_transfer("multipart/related", _content_type);
                        }
                    }
                    else
                    {
                        docStrm = rsp.begin_document_transfer(container_type, _content_type);
                    }
                }

                std::string sContentName;

                if (bAddStudyUID2name)
                {
                    sContentName = study_uid + "/";
                }
                sContentName += oi.uid;

                if (!docStrm->begin_document(sContentName, writer.first))
                {
                    return makeOFCondition(OFM_somiwapi,
                        EWebAPICond_StreamError,
                        OF_error,
                        ("begin_document (" + storage_name + ":" + study_uid + ":" + oi.uid + ") FAILED").c_str());
                }

                {
                    somi::web::OStream ostream(docStrm);

                    OFCondition wc = writer.second->write(ostream);
                    if (wc.bad())
                    {
                        return makeOFCondition(OFM_somiwapi,
                            EWebAPICond_StreamError,
                            OF_error,
                            ("write document (" + storage_name + ":" + study_uid + ":" + oi.uid + ") FAILED (" + wc.text()
                                + ") at " + std::to_string(docStrm->wtellp()) + " bytes")
                                .c_str());
                    }
                }

                if (!docStrm->end_document())
                {
                    return makeOFCondition(OFM_somiwapi,
                        EWebAPICond_StreamError,
                        OF_error,
                        ("end document (" + storage_name + ":" + study_uid + ":" + oi.uid + ") FAILED").c_str());
                }
            }
            catch (const std::exception& e)
            {
                rsp.reportInternalError();
                return makeOFCondition(OFM_somiwapi, EWebAPICond_StreamError, OF_error, e.what());
            }
            stat_num_parts++;
        }
        stat_num_documents++;
    }
    if (docStrm)
    {
        docStrm->finish();
        _somiVLOG_DEBUG("Streamed %d documents containing %d parts, totally %u bytes",
            stat_num_documents,
            stat_num_parts,
            (unsigned int) docStrm->wtellp());
    }
    else
    {
        rsp.reportNotFound();
        return makeOFCondition(OFM_somiwapi, EWebAPICond_InstanceNotFound, OF_error, "No documents for streaming");
    }

    return EC_Normal;
}

OFCondition SomiWebWADOhandler::instances(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    /*
        Instance Resources
        we support:
            multipart/related; type="application/dicom"
            multipart/related; type="application/octet-stream"
            application/dicom (only for single object)
    */

    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;
    std::string doc_container_type, doc_content_type;

    {
        auto ac = req.accepts("application/dicom", {});

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicom, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "simple";
        doc_content_type = "application/dicom";
    }

    {
        auto ac = req.accepts("multipart/related", { { "type", "application/dicom" } });

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicom, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "multipart/related";
        doc_content_type = "application/dicom";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("application/zip", {});

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicom, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "application/zip";
        doc_content_type = "application/dicom";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("multipart/related", { { "type", "application/octet-stream" } });

        if (ac.size())
            return bulkdata(req, rsp, list);

        ac = req.accepts("multipart/related", { { "type", "image/*" } });
        if (ac.size())
        {
            // support obsolete dicomweb request of frames data from instances resources
            return pixeldata(req, rsp, list);
        }

        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify valid Accept header, we got this " + req.header("accept")).c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    // add special syntax which we may be prefere to return
    if (m_image_preferred_syntax != EXS_Unknown)
    {
        bool can_require = false;
        // std::string charset;

        if (doc_container_type == "multipart/related" || doc_container_type == "simple")
        {
            // validate client is not require only explicit syntaxes
            if (std::any_of(doc_variants.cbegin(),
                    doc_variants.cend(),
                    [](const auto& dv)
                    {
                        return dv.first.syntax == EXS_Unknown;
                    }))
                can_require = true;
        }
        if (can_require)
        {
            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicom, "", m_image_preferred_syntax),
                somi::repr::DicomDocumentView());
        }
    }

    _somiVLOG_DEBUG("Instance Resources container %s : %s", doc_container_type.c_str(), doc_content_type.c_str());

    if (debugLevelVerbosity())
    {
        std::string s;
        for (const auto& dvc : doc_variants)
        {
            if (s.length())
                s += ", ";
            s += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                s += "; charset=" + dvc.first.charset;
            s += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                s += "*";
            else
                s += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", s.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    return stream(storage_name,
        study_uid,
        list,
        rsp,
        doc_container_type,
        doc_content_type,
        [&doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            somi::repr::DicomDocument* pDoc = new somi::repr::DicomDocument(obj);
            rc.first = pDoc->prepare_best_of(doc_variants);
            rc.second.reset(pDoc);

            return rc;
        });
}

OFCondition SomiWebWADOhandler::metadata(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    std::string doc_container_type, doc_content_type;
    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;
    [[maybe_unused]] somi::repr::DocumentType req_type = somi::repr::DocumentType::Unknown;

    {
        auto ac = req.accepts("application/dicom+json", {});
        if (ac.empty())
            ac = req.accepts("application/json", {});

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset = "ISO_IR 192";

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicomJSON, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        req_type = somi::repr::DocumentType::ApplicationDicomJSON;
        doc_container_type = "json";
        doc_content_type = "application/dicom+json; charset=utf-8";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("multipart/related", { { "type", "application/dicom+xml" } });

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset = "ISO_IR 192";

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationDicomXML, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        req_type = somi::repr::DocumentType::ApplicationDicomXML;
        doc_container_type = "multipart/related";
        doc_content_type = "application/dicom+xml; charset=utf-8";
    }

    if (doc_variants.empty())
    {
        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify header with 'Accept: multipart/related; type=application/dicom+xml' or 'Accept: application/dicom+json', we got this "
                + req.header("accept"))
                .c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    _somiVLOG_DEBUG("Metadata container %s : %s", doc_container_type.c_str(), doc_content_type.c_str());

    if (debugLevelVerbosity())
    {
        std::string s;
        for (const auto& dvc : doc_variants)
        {
            if (s.length())
                s += ", ";
            s += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                s += "; charset=" + dvc.first.charset;
            s += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                s += "*";
            else
                s += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", s.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    return stream(storage_name,
        study_uid,
        list,
        rsp,
        doc_container_type,
        doc_content_type,
        [&req, &storage_name, &study_uid, &doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            std::string series_uid, sop_instance_uid;
            obj.getDataset()->findAndGetOFStringArray(DCM_SeriesInstanceUID, series_uid);
            obj.getDataset()->findAndGetOFStringArray(DCM_SOPInstanceUID, sop_instance_uid);

            std::unique_ptr<somi::repr::DicomMetadataDocument> document
                = std::make_unique<somi::repr::DicomMetadataDocument>(obj,
                    SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE,
                    getBulkRetrieveURL(req, storage_name, study_uid, series_uid, sop_instance_uid));
            rc.first = document->prepare_best_of(doc_variants);
            rc.second = std::move(document);

            return rc;
        });
}

OFCondition SomiWebWADOhandler::rendered(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    /*
        Rendered Resources
        we support:

    for single part documents: image/jpeg, image/png, text/html, text/plain, text/xml, TODO: add application/pdf, video/X
    for all documents: multipart/related; type=image/jpeg, image/png, text/html, text/plain, text/xml, TODO: add
    application/pdf, video/X

    */
    std::string doc_container_type, doc_content_type;
    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;
    std::vector<int> frames;
    std::string s;

    if (req.param("frames", s))
    {
        try
        {
            std::vector<std::string> re = somi::strutil::split(s, ",");
            std::transform(re.cbegin(),
                re.cend(),
                std::back_inserter(frames),
                [](const auto& ss)
                {
                    return std::stol(ss);
                });
        }
        catch (const std::exception& e)
        {
            OFCondition bc = makeOFCondition(
                OFM_somiwapi, EWebAPICond_InvalidParameter, OF_error, ("Invalid parameter 'frames' = " + s).c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
    }
    // check if simple
    {
        auto ac = req.accepts("image/jpeg", {});

        // for (const auto& a : ac)
        for (size_t i = 0; i < ac.size(); i++)
        {
            std::string charset;  // it is useless for pixeldata (?), leave it empty
            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPEG, charset, EXS_Unknown),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "simple";
        doc_content_type = "image/jpeg";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("image/png", {});

        // for (const auto& a : ac)
        for (size_t i = 0; i < ac.size(); i++)
        {
            std::string charset;  // it is useless for pixeldata (?), leave it empty
            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImagePNG, charset, EXS_Unknown),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "simple";
        doc_content_type = "image/png";
    }
    // TBD other single part documents

    // check if multipart
    if (doc_variants.empty())
    {
        auto ac = req.accepts("multipart/related", { { "type", "image/jpeg" } });

        // for (const auto& a : ac)
        for (size_t i = 0; i < ac.size(); i++)
        {
            std::string charset;  // it is useless for pixeldata (?), leave it empty
            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPEG, charset, EXS_Unknown),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "multipart/related";
        doc_content_type = "image/jpeg";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("multipart/related", { { "type", "image/png" } });

        // for (const auto& a : ac)
        for (size_t i = 0; i < ac.size(); i++)
        {
            std::string charset;  // it is useless for pixeldata (?), leave it empty
            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImagePNG, charset, EXS_Unknown),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "multipart/related";
        doc_content_type = "image/png";
    }

    // TBD other multiparts

    if (doc_variants.empty())
    {
        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify valid Accept header, we got this " + req.header("accept")).c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    _somiVLOG_DEBUG("Instance Rendered container %s : %s", doc_container_type.c_str(), doc_content_type.c_str());

    if (debugLevelVerbosity())
    {
        std::string tempStr;
        for (const auto& dvc : doc_variants)
        {
            if (tempStr.length())
                tempStr += ", ";
            tempStr += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                tempStr += "; charset=" + dvc.first.charset;
            tempStr += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                tempStr += "*";
            else
                tempStr += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", tempStr.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    return stream(storage_name,
        study_uid,
        list,
        rsp,
        doc_container_type,
        doc_content_type,
        [&frames, &doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            somi::repr::DicomBulkDataDocument* pDoc = new somi::repr::DicomBulkDataDocument(obj, frames);
            rc.first = pDoc->prepare_best_of(doc_variants);
            rc.second.reset(pDoc);

            return rc;
        });
}

OFCondition SomiWebWADOhandler::thumbnail(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;

    std::string s;
    std::vector<int> viewport;
    // cppcheck-suppress variableScope
    std::vector<int> frames;

    bool has_window = false;
    float window_center = 1.0, window_width = 1.0;
    // cppcheck-suppress variableScope
    std::string window_function;

    if (req.param("frames", s))
    {
        try
        {
            std::vector<std::string> re = somi::strutil::split(s, ",");
            std::transform(re.cbegin(),
                re.cend(),
                std::back_inserter(frames),
                [](const auto& ss)
                {
                    return std::stol(ss);
                });
        }
        catch (const std::exception& e)
        {
            OFCondition bc = makeOFCondition(
                OFM_somiwapi, EWebAPICond_InvalidParameter, OF_error, ("Invalid parameter 'frames' = " + s).c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
    }

    if (req.param("viewport", s))
    {
        try
        {
            std::vector<std::string> re = somi::strutil::split(s, ",");
            std::transform(re.cbegin(),
                re.cend(),
                std::back_inserter(viewport),
                [](const auto& ss)
                {
                    return std::stol(ss);
                });
        }
        catch (const std::exception& e)
        {
            OFCondition bc = makeOFCondition(OFM_somiwapi,
                EWebAPICond_InvalidParameter,
                OF_error,
                ("Invalid parameter 'viewport' = " + s + " [" + e.what() + "]").c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
        if (viewport.size() != 2 && viewport.size() != 6)
        {
            OFCondition bc = makeOFCondition(OFM_somiwapi,
                EWebAPICond_InvalidParameter,
                OF_error,
                ("Invalid parameter 'viewport' = " + s + " [" + std::to_string(viewport.size()) + "]").c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
    }

    if (req.param("window", s))
    {
        try
        {
            std::vector<std::string> re = somi::strutil::split(s, ",");
            switch (re.size())
            {
                case 2:
                    window_center = std::stof(re[0]);
                    window_width = std::stof(re[1]);
                    window_function = "linear";
                    break;
                case 3:
                    window_center = std::stof(re[0]);
                    window_width = std::stof(re[1]);
                    window_function = re[2];
                    break;
                default:
                {
                    OFCondition bc = makeOFCondition(
                        OFM_somiwapi, EWebAPICond_InvalidParameter, OF_error, ("Invalid parameter 'window' = " + s).c_str());
                    rsp.reportError(400, bc.text());
                    return bc;
                }
            }
        }
        catch (const std::exception& e)
        {
            OFCondition bc = makeOFCondition(
                OFM_somiwapi, EWebAPICond_InvalidParameter, OF_error, ("Invalid parameter 'viewport' = " + s).c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
        has_window = true;
    }

    {
        auto ac = req.accepts("image/jpeg", {});

        for (const auto& a : ac)
        {
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            doc_variants.emplace_back(somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ThumbnailJPEG, charset),
                somi::repr::DicomDocumentView());

            if (has_window)
                doc_variants.back().second.set_window(window_center, window_width);
            if (viewport.size() >= 2)
                doc_variants.back().second.set_viewport(viewport[0], viewport[1]);
        }
    }

    {
        auto ac = req.accepts("image/png", {});

        for (const auto& a : ac)
        {
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            doc_variants.emplace_back(somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ThumbnailPNG, charset),
                somi::repr::DicomDocumentView());

            if (has_window)
                doc_variants.back().second.set_window(window_center, window_width);
            if (viewport.size() >= 2)
                doc_variants.back().second.set_viewport(viewport[0], viewport[1]);
        }
    }

    if (doc_variants.empty())
    {
        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify header with 'Accept: image/jpeg' or 'Accept: image/png', we got this " + req.header("accept"))
                .c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    _somiLOG_DEBUG("Thumbnail container : simple");

    if (debugLevelVerbosity())
    {
        std::string tempStr;
        for (const auto& dvc : doc_variants)
        {
            if (tempStr.length())
                tempStr += ", ";
            tempStr += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                tempStr += "; charset=" + dvc.first.charset;
            tempStr += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                tempStr += "*";
            else
                tempStr += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", tempStr.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    std::vector<somi::storage::ObjectInfo> ilist;
    ilist.push_back(list[0]);

    return stream(storage_name,
        study_uid,
        ilist,
        rsp,
        "simple",
        "",
        [&doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            std::unique_ptr<somi::repr::DicomThumbnailDocument> document
                = std::make_unique<somi::repr::DicomThumbnailDocument>(obj);
            rc.first = document->prepare_best_of(doc_variants);
            rc.second = std::move(document);

            return rc;
        });
}

OFCondition SomiWebWADOhandler::bulkdata(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;
    std::string doc_container_type, doc_content_type;
    std::string uri;

    req.param("uri", uri);

    if (uri.empty() || uri == DCM_PixelData.toString())
        return pixeldata(req, rsp, list);

    {
        auto ac = req.accepts("multipart/related", { { "type", "application/octet-stream" } });

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            std::string charset;

            auto itk = a.find("charset");
            if (itk != a.end())
                charset = itk->second;

            itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationOctetStream, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "multipart/related";
        doc_content_type = "application/octet-stream";
    }

    if (doc_variants.empty())
    {
        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify valid Accept header, we got this " + req.header("accept")).c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    _somiVLOG_DEBUG("Instance Bulkdata container %s : %s", doc_container_type.c_str(), doc_content_type.c_str());

    if (debugLevelVerbosity())
    {
        std::string s;
        for (const auto& dvc : doc_variants)
        {
            if (s.length())
                s += ", ";
            s += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                s += "; charset=" + dvc.first.charset;
            s += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                s += "*";
            else
                s += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", s.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    return stream(storage_name,
        study_uid,
        list,
        rsp,
        doc_container_type,
        doc_content_type,
        [&uri, &doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            somi::repr::DicomBulkDataDocument* pDoc = new somi::repr::DicomBulkDataDocument(obj, uri);
            rc.first = pDoc->prepare_best_of(doc_variants);
            rc.second.reset(pDoc);

            return rc;
        });
}

OFCondition SomiWebWADOhandler::pixeldata(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list)
{
    std::vector<std::pair<somi::repr::DicomDocumentParameters, somi::repr::DicomDocumentView>> doc_variants;
    std::string doc_container_type, doc_content_type;

    std::string s;
    std::vector<int> frames;

    if (req.param("frames", s))
    {
        try
        {
            std::vector<std::string> re = somi::strutil::split(s, ",");
            std::transform(re.cbegin(),
                re.cend(),
                std::back_inserter(frames),
                [](const auto& ss)
                {
                    return std::stol(ss);
                });
        }
        catch (const std::exception& e)
        {
            OFCondition bc = makeOFCondition(
                OFM_somiwapi, EWebAPICond_InvalidParameter, OF_error, ("Invalid parameter 'frames' = " + s).c_str());
            rsp.reportError(400, bc.text());
            return bc;
        }
    }

    {
        auto ac = req.accepts("multipart/related", { { "type", "application/octet-stream" } });

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax
                = EXS_LittleEndianExplicit;  // pixeldata is always uncompressed for application/octet-stream
            std::string charset;             // it is useless for pixeldata (?), leave it empty

            auto itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            doc_variants.emplace_back(
                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ApplicationOctetStream, charset, syntax),
                somi::repr::DicomDocumentView());
        }

        doc_container_type = "multipart/related";
        doc_content_type = "application/octet-stream";
    }

    if (doc_variants.empty())
    {
        auto ac = req.accepts("multipart/related", { { "type", "image/*" } });

        for (const auto& a : ac)
        {
            E_TransferSyntax syntax = EXS_Unknown;
            // cppcheck-suppress variableScope
            std::string charset;

            // Unused q
            // float q = 1.0f;

            /*auto itk = a.find("q");
            if (itk != a.end())
            {
                const char *str = itk->second.c_str();
                char* str_end = NULL;

                q = std::strtof(str, &str_end);
                if (str_end == str || q < 0.0f || q > 1.0f)
                    q = 1.0f;
            }*/

            auto itk = a.find("transfer-syntax");
            if (itk != a.end() && itk->second != "*")
            {
                syntax = DcmXfer(itk->second.c_str()).getXfer();
                if (syntax == EXS_Unknown)
                    continue;
            }

            itk = a.find("type");
            if (itk != a.end())
            {
                if (itk->second == "image/*")
                {
                    doc_variants.emplace_back(
                        somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPEG, charset, EXS_Unknown),
                        somi::repr::DicomDocumentView());
                    doc_variants.emplace_back(
                        somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageDicomRLE, charset, EXS_Unknown),
                        somi::repr::DicomDocumentView());
                    doc_variants.emplace_back(
                        somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJLS, charset, EXS_Unknown),
                        somi::repr::DicomDocumentView());
                    doc_variants.emplace_back(
                        somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJP2, charset, EXS_Unknown),
                        somi::repr::DicomDocumentView());
                    doc_variants.emplace_back(
                        somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPX, charset, EXS_Unknown),
                        somi::repr::DicomDocumentView());
                }
                else
                {
                    somi::repr::DocumentType dt = somi::repr::from_string(itk->second);
                    switch (dt)
                    {
                        case somi::repr::DocumentType::ImageJPEG:
                            doc_variants.emplace_back(
                                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPEG, charset, EXS_Unknown),
                                somi::repr::DicomDocumentView());
                            break;
                        case somi::repr::DocumentType::ImageDicomRLE:
                            doc_variants.emplace_back(somi::repr::DicomDocumentParameters(
                                                          somi::repr::DocumentType::ImageDicomRLE, charset, EXS_Unknown),
                                somi::repr::DicomDocumentView());
                            break;
                        case somi::repr::DocumentType::ImageJLS:
                            doc_variants.emplace_back(
                                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJLS, charset, EXS_Unknown),
                                somi::repr::DicomDocumentView());
                            break;
                        case somi::repr::DocumentType::ImageJP2:
                            doc_variants.emplace_back(
                                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJP2, charset, EXS_Unknown),
                                somi::repr::DicomDocumentView());
                            break;
                        case somi::repr::DocumentType::ImageJPX:
                            doc_variants.emplace_back(
                                somi::repr::DicomDocumentParameters(somi::repr::DocumentType::ImageJPX, charset, EXS_Unknown),
                                somi::repr::DicomDocumentView());
                            break;
                        default:
                            continue;
                    }
                }
            }
        }
    }

    if (doc_variants.empty())
    {
        OFCondition bc = makeOFCondition(OFM_somiwapi,
            EWebAPICond_InvalidParameter,
            OF_error,
            ("please specify valid Accept header, we got this " + req.header("accept")).c_str());
        rsp.reportError(406, bc.text());
        return bc;
    }

    _somiVLOG_DEBUG("Instance Pixeldata container %s : %s", doc_container_type.c_str(), doc_content_type.c_str());

    if (debugLevelVerbosity())
    {
        std::string tempStr;
        for (const auto& dvc : doc_variants)
        {
            if (tempStr.length())
                tempStr += ", ";
            tempStr += somi::repr::to_string(dvc.first.doc_type);
            if (dvc.first.charset.length())
                tempStr += "; charset=" + dvc.first.charset;
            tempStr += "; transfer-syntax=";
            if (dvc.first.syntax == EXS_Unknown)
                tempStr += "*";
            else
                tempStr += DcmXfer(dvc.first.syntax).getXferID();
        }
        _somiVLOG_DEBUG("Output variants: %s", tempStr.c_str());
    }

    std::string storage_name, study_uid;

    req.param("storage", storage_name);
    // will use default storage if the param is empty
    if (storage_name.empty())
    {
        storage_name = WADO_DEF_STORAGENAME;
    }

    req.param("studyuid", study_uid);

    return stream(storage_name,
        study_uid,
        list,
        rsp,
        doc_container_type,
        doc_content_type,
        [&frames, &doc_variants](DcmFileFormat& obj)
        {
            std::pair<OFCondition, std::unique_ptr<somi::repr::Document>> rc;

            somi::repr::DicomBulkDataDocument* pDoc = new somi::repr::DicomBulkDataDocument(obj, frames);
            rc.first = pDoc->prepare_best_of(doc_variants);
            rc.second.reset(pDoc);

            return rc;
        });
}

std::string SomiWebWADOhandler::getBulkRetrieveURL(const somi::web::HTTPRequest& req,
    std::string storage_name,
    std::string study_uid,
    std::string series_uid,
    std::string inst_uid)
{
    std::string url = req.protocol() + "://" + req.host() + "/api/storages/" + storage_name + "/rs/studies/"
        + somi::web::url_encode(study_uid) + "/series/" + somi::web::url_encode(series_uid) + "/instances/"
        + somi::web::url_encode(inst_uid) + "/bulkdata";

    url += "?";
    //    url += "&accept=" + somi::web::url_encode("multipart/related; type=application/octet-stream");
    url += "&uri=";

    return url;
}

}
}