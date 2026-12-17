/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: src/jsonreader.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: Helper class for converting a JSON document to DICOM file or data set (deep adaptation of dcmtk/libdcxml)
 *
 */

#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcswap.h>
#include <somi/error.h>
#include <somi/representation/jsonreader.h>
#include <json/reader.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcspchrs.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>
#include <exception>
#include <fstream>
#include <string>
#include <vector>

#include "json/forwards.h"
#include "json/value.h"

makeOFConditionConst(EC_SOMI_JSONParseError, OFM_somirepr, ESOMI_JSONParseError, OF_error, "JSON parse error");
makeOFConditionConst(
    EC_SOMI_JSONValidationFailure, OFM_somirepr, ESOMI_JSONValidationFailure, OF_error, "JSON document validation failure");

namespace somi
{
namespace repr
{

DicomJsonReader::DicomJsonReader()
{
}

DicomJsonReader::~DicomJsonReader()
{
}

bool DicomJsonReader::convertUtf8ToCharset(const std::string& fromString, std::string& toString)
{
    bool result = EncodingHandler_.convertString(fromString, toString).good();

    return result;
}

OFCondition DicomJsonReader::createNewElement(const Json::ValueConstIterator& current, DcmElement*& newElem)
{
    OFCondition result = EC_IllegalCall;
    /* check whether node is valid */
    if (current->isObject())
    {
        /* get required information from JSON element */
        std::string elemTag = current.name();
        Json::Value elemVR = current->get("vr", Json::nullValue);

        /* convert tag string */
        DcmTagKey dcmTagKey;
        unsigned int group = 0xffff;
        unsigned int elem = 0xffff;
        /* make sure that "tag" attribute exists */
        if (elemTag.empty())
        {
            result = makeOFCondition(OFM_somirepr, ESOMI_JSONParseError, OF_error, "empty tag name");
        }
        else if (!elemVR.isString())
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_JSONParseError,
                OF_error,
                (std::string("missing 'vr' attribute for node '") + current.name() + "'").c_str());
        }
        /* determine group and element number from "tag" */
        else if (elemTag.length() == 8)
        {
            try
            {
                group = static_cast<unsigned int>(std::stoul(elemTag.substr(0, 4), nullptr, 16));
                elem = static_cast<unsigned int>(std::stoul(elemTag.substr(4, 4), nullptr, 16));

                dcmTagKey.set(OFstatic_cast(Uint16, group), OFstatic_cast(Uint16, elem));
                DcmTag dcmTag(dcmTagKey);
                /* convert vr string */
                DcmVR dcmVR(elemVR.asString().c_str());
                DcmEVR dcmEVR = dcmVR.getEVR();
                if (dcmEVR == EVR_UNKNOWN)
                {
#if 0
                    DCMDATA_WARN("invalid 'vr' attribute (" << elemVR.asString()
                                 << ") for " << dcmTag << ", using unknown VR");
#endif
                }
                /* check for correct vr */
                const DcmEVR tagEVR = dcmTag.getEVR();
                if ((tagEVR != dcmEVR) && (dcmEVR != EVR_UNKNOWN) && (tagEVR != EVR_UNKNOWN)
                    && ((dcmTagKey != DCM_LUTData) || ((dcmEVR != EVR_US) && (dcmEVR != EVR_SS) && (dcmEVR != EVR_OW)))
                    && ((tagEVR != EVR_xs) || ((dcmEVR != EVR_US) && (dcmEVR != EVR_SS)))
                    && (((tagEVR != EVR_ox) && (tagEVR != EVR_px)) || ((dcmEVR != EVR_OB) && (dcmEVR != EVR_OW))))
                {
#if 0
                    DCMDATA_WARN("element " << dcmTag << " has wrong VR (" << dcmVR.getVRName()
                                 << "), correct is " << dcmTag.getVR().getVRName());
#endif
                }
                if (dcmEVR != EVR_UNKNOWN)
                    dcmTag.setVR(dcmVR);
                /* create DICOM element */
                result = DcmItem::newDicomElementWithVR(newElem, dcmTag);
            }
            catch (std::exception& ex)
            {
                result = makeOFCondition(OFM_somirepr,
                    ESOMI_JSONParseError,
                    OF_error,
                    (std::string("invalid node name '") + elemTag + "' " + ex.what()).c_str());
            }
        }
        else
        {
            result = makeOFCondition(
                OFM_somirepr, ESOMI_JSONParseError, OF_error, (std::string("invalid node name '") + elemTag + "'").c_str());
        }
        if (result.bad())
        {
            /* delete new element if an error occurred */
            delete newElem;
            newElem = NULL;
        }
    }
    return result;
}


OFCondition DicomJsonReader::putElementContent(const Json::Value& current, DcmElement* element)
{
    OFCondition result = EC_Normal;
    /* check whether node and element are valid */
    if (current.isObject() && (element != NULL))
    {
        DcmEVR dcmEVR = element->getVR();

        /* get the JSON node content */
        if (current.isMember("Value"))
        {
            Json::Value jsonVal = current["Value"];

            if (jsonVal.isArray())
            {
                std::vector<std::string> values;

                // definitely it can be enhanced
                for (Json::ArrayIndex i = 0; i < jsonVal.size(); i++)
                {
                    Json::Value jsonValElem = jsonVal[i];

                    if (jsonValElem.type() == Json::realValue)
                    {
                        double doubleVal = jsonValElem.asDouble();
                        char buffer[64];
                        OFStandard::ftoa(buffer, sizeof(buffer), doubleVal, 0, 0, 17);
                        values.emplace_back(buffer);
                    }
                    else if (jsonValElem.isNumeric() || jsonValElem.isNull() || jsonValElem.isString())
                    {
                        std::string elemVal = jsonValElem.asString();
                        std::string dicomVal;

                        /* convert character set from UTF-8 (for specific VRs only) */
                        if (element->isAffectedBySpecificCharacterSet() && (elemVal.length() > 0)
                            && convertUtf8ToCharset(elemVal, dicomVal))
                        {
                            values.emplace_back(dicomVal);
                        }
                        else
                        {
                            values.emplace_back(elemVal);
                        }
                    }
                    else if (jsonValElem.isObject() && dcmEVR == EVR_PN)
                    {
                        Json::Value alphaNameJson = jsonValElem["Alphabetic"];
                        Json::Value ideoNameJson = jsonValElem["Ideographic"];
                        Json::Value phoNameJson = jsonValElem["Phonetic"];

                        std::string elemVal, dicomVal;

                        if (phoNameJson.isString())
                        {
                            elemVal = "=" + phoNameJson.asString();
                        }
                        if (ideoNameJson.isString())
                        {
                            elemVal = "=" + ideoNameJson.asString() + elemVal;
                        }
                        else if (elemVal.length())
                        {
                            elemVal = "=" + elemVal;
                        }
                        if (alphaNameJson.isString())
                        {
                            elemVal = alphaNameJson.asString() + elemVal;
                        }

                        if (convertUtf8ToCharset(elemVal, dicomVal))
                        {
                            values.emplace_back(dicomVal);
                        }
                        else
                        {
                            values.emplace_back(elemVal);
                        }
                    }
                    else
                    {
                        result
                            = makeOFCondition(OFM_somirepr, ESOMI_JSONInvalidTag, OF_error, "invalid type of Value component");
                        break;
                    }
                }

                if (result.good())
                {
                    std::string dicomVal;

                    for (std::vector<std::string>::size_type i = 0; i < values.size(); i++)
                    {
                        if (i)
                            dicomVal += '\\';
                        dicomVal += values[i];
                    }
                    /* set the value of the newly created element */
                    result = element->putOFStringArray(dicomVal);
                }
            }
            else
            {
                result = makeOFCondition(OFM_somirepr, ESOMI_JSONInvalidTag, OF_error, "invalid type of Value node");
            }
        }
        else if (current.isMember("InlineBinary"))
        {
            Json::Value jsonVal = current["InlineBinary"];
            std::string elemVal = jsonVal.asString();

            Uint8* data = NULL;
            const size_t length = OFStandard::decodeBase64(elemVal, data);
            if (length > 0)
            {
                if (dcmEVR == EVR_OW)
                {
                    /* Base64 decoder produces big endian output data, convert to local byte order */
                    swapIfNecessary(gLocalByteOrder, EBO_BigEndian, data, OFstatic_cast(Uint32, length), sizeof(Uint16));
                }
                result = element->putUint8Array(data, OFstatic_cast(Uint32, length));
                /* delete buffer since data is copied into the element */
                delete[] data;
            }
        }
        else if (current.isMember("BulkDataURI"))
        {
            // TODO: parse URI and fetch data if possible
            result = EC_Normal;  // EC_MissingValue;
        }
    }
    else
        result = EC_IllegalCall;

    return result;
}

OFCondition DicomJsonReader::parseElement(DcmMetaInfo* metainfo, DcmItem* dataset, const Json::ValueConstIterator& current)
{
    DcmElement* newElem = NULL;
    /* create new DICOM element from JSON element */
    OFCondition result = createNewElement(current, newElem);

    if (newElem->getGTag() == 0x0002 && !metainfo)
        return EC_SOMI_JSONParseError;

    if (result.good())
        result = putElementContent(*current, newElem);

    if (newElem->getGTag() == 0x0002)
    {
        /* insert the new element into the metainfo */
        if (result.good())
            result = metainfo->insert(newElem, true /*replaceOld*/);
    }
    else
    {
        /* insert the new element into the dataset */
        if (result.good())
            result = dataset->insert(newElem, true /*replaceOld*/);
    }
    if (result.bad())
    {
        /* delete element if insertion or putting the value failed */
        delete newElem;
    }

    return result;
}

OFCondition DicomJsonReader::parseSequence(
    DcmSequenceOfItems* sequence, const Json::ValueConstIterator& current, E_TransferSyntax xfer, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    if (sequence != NULL && current->isObject() && current->isMember("Value"))
    {
        Json::Value jsonVal = current->get("Value", Json::nullValue);

        if (jsonVal.isArray())
        {
            for (auto it = jsonVal.begin(); it != jsonVal.end(); ++it)
            {
                if (it->isObject())
                {
                    DcmItem* newItem = new DcmItem();
                    if (newItem != NULL)
                    {
                        sequence->insert(newItem);
                        /* proceed parsing the item content */
                        result = parseDataSet(nullptr, newItem, *it, xfer, stopOnError);
                    }
                }
                else
                {
                    // DCMDATA_WARN("unexpected node '" << it.name() << "', 'item' expected, skipping");
                }

                /* check for errors */
                if (result.bad())
                {
                    if (stopOnError)
                    {
                        /* exit the loop and return with an error */
                        break;
                    }
                    else
                    {
                        /* ignore the error */
                        result = EC_Normal;
                    }
                }
            }
        }
        else
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_JSONParseError,
                OF_error,
                (std::string("invalid sequence '") + current.name() + "'").c_str());
        }
    }
    else
        result = EC_IllegalCall;
    return result;
}


OFCondition DicomJsonReader::parsePixelSequence(
    DcmPixelSequence* sequence, const Json::ValueConstIterator& current, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    if (sequence != NULL && current->isObject() && current->isMember("Value"))
    {
        Json::Value jsonVal = current->get("Value", Json::nullValue);

        if (jsonVal.isArray())
        {
            for (auto it = jsonVal.begin(); it != jsonVal.end(); ++it)
            {
                if (it->isObject())
                {
                    /* create new pixel item */
                    DcmPixelItem* newItem = new DcmPixelItem(DCM_PixelItemTag);
                    if (newItem != NULL)
                    {
                        sequence->insert(newItem);
                        /* put pixel data into the item */
                        result = putElementContent(*it, newItem);
                    }
                }
                else
                {
                    // DCMDATA_WARN("unexpected node '" << it.name() << "', 'pixel-item' expected, skipping");
                }

                /* check for errors */
                if (result.bad())
                {
                    if (stopOnError)
                    {
                        /* exit the loop and return with an error */
                        break;
                    }
                    else
                    {
                        /* ignore the error */
                        result = EC_Normal;
                    }
                }
            }
        }
        else
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_JSONParseError,
                OF_error,
                (std::string("invalid sequence '") + current.name() + "'").c_str());
        }
    }
    else
        result = EC_IllegalCall;
    return result;
}

OFCondition DicomJsonReader::parseDataSet(
    DcmMetaInfo* metainfo, DcmItem* dataset, const Json::Value& current, E_TransferSyntax xfer, const bool stopOnError)
{
    if (!current.isObject())
        return EC_IllegalCall;

    OFCondition result = EC_Normal;

    for (auto it = current.begin(); it != current.end(); ++it)
    {
        std::string elemVR;

        if (it->isMember("vr"))
            elemVR = it->get("vr", Json::nullValue).asString();

        if (elemVR == "SQ")
        {
            DcmElement* newElem = NULL;
            /* create new sequence element */
            if (createNewElement(it, newElem).good())
            {
                /* insert new sequence element into the dataset */
                result = dataset->insert(newElem, true /*replaceOld*/);
                if (result.good())
                {
                    /* special handling for compressed pixel data */
                    if (newElem->getTag() == DCM_PixelData)
                    {
                        /* create new pixel sequence */
                        DcmPixelSequence* sequence = new DcmPixelSequence(DCM_PixelSequenceTag);
                        if (sequence != NULL)
                        {
                            if (newElem->ident() == EVR_PixelData)
                            {
                                /* ... insert it into the dataset and proceed with the pixel items */
                                OFstatic_cast(DcmPixelData*, newElem)->putOriginalRepresentation(xfer, NULL, sequence);
                                result = parsePixelSequence(sequence, it, stopOnError);
                            }
                            else
                            {
                                // DCMDATA_WARN("wrong VR for 'sequence' element with pixel data, ignoring child nodes");
                            }
                        }
                    }
                    else
                    {
                        /* proceed parsing the items of the sequence */
                        if (newElem->ident() == EVR_SQ)
                            result = parseSequence(OFstatic_cast(DcmSequenceOfItems*, newElem), it, xfer, stopOnError);
                        else
                        {
                            // DCMDATA_WARN("wrong VR for 'sequence' element, ignoring child nodes");
                        }
                    }
                }
                else
                {
                    /* delete element if insertion failed */
                    delete newElem;
                }
            }
        }
        else
        {
            result = parseElement(metainfo, dataset, it);
        }

        /* check for errors */
        if (result.bad())
        {
            if (stopOnError)
            {
                /* exit the loop and return with an error */
                break;
            }
            else
            {
                /* ignore the error */
                result = EC_Normal;
            }
        }
    }
    return result;
}


OFCondition DicomJsonReader::initCharacterEncoding(const Json::Value& doc)
{
    OFCondition result;

    // get the target character set encoding
    Json::Value charEncJson = doc["00080005"];

    if (charEncJson.isObject() && charEncJson.isMember("Value"))
    {
        Json::Value jsonVal = charEncJson["Value"];

        if (jsonVal.isArray())
        {
            std::vector<std::string> values;

            // definitely it can be enhanced
            for (Json::ArrayIndex i = 0; i < jsonVal.size(); i++)
            {
                Json::Value jsonValElem = jsonVal[i];

                if (jsonValElem.isNull() || jsonValElem.isString())
                {
                    values.emplace_back(jsonValElem.asString());
                }
            }
            std::string dicomVal;
            for (std::vector<std::string>::size_type i = 0; i < values.size(); i++)
            {
                if (i)
                    dicomVal += '\\';
                dicomVal += values[i];
            }
            result = EncodingHandler_.selectCharacterSet("ISO_IR 192", dicomVal);
        }
        else
            result = EC_SOMI_JSONParseError;
    }
    else
    {
        // convert to Default Repertoire
        result = EncodingHandler_.selectCharacterSet("ISO_IR 192", "");
    }

    return result;
}

OFCondition DicomJsonReader::readJsonDocument(
    const Json::Value& doc, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    xfer = EXS_LittleEndianExplicit;

    if (!doc.isObject())
        result = EC_SOMI_JSONParseError;

    if (result.good())
    {
        result = initCharacterEncoding(doc);
    }

    if (result.good())
    {
        Json::Value charEncJson = doc["00080005"];
        if (charEncJson.isString())
            initCharacterEncoding(charEncJson);

        result = parseDataSet(fileformat.getMetaInfo(), fileformat.getDataset(), doc, xfer, stopOnError);
    }

    return result;
}

OFCondition DicomJsonReader::readJsonStream(
    std::istream& is, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError)
{
    OFCondition result = EC_Normal;

    Json::Value doc;

    try
    {
        Json::CharReaderBuilder rbuilder;

        rbuilder["allowSpecialFloats"] = true;

        std::string errs;
        bool ok = Json::parseFromStream(rbuilder, is, &doc, &errs);

        if (!ok)
            return makeOFCondition(
                OFM_somirepr, ESOMI_JSONParseError, OF_error, (std::string("JSON parse error: ") + errs).c_str());
    }
    catch (const std::exception& ex)
    {
        return makeOFCondition(
            OFM_somirepr, ESOMI_JSONParseError, OF_error, (std::string("JSON parse error: ") + ex.what()).c_str());
    }

    return readJsonDocument(doc, fileformat, xfer, stopOnError);
}

OFCondition DicomJsonReader::readJsonFile(
    const char* ifname, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError)
{
    if (!ifname)
        return EC_IllegalCall;

    std::ifstream istrm;

    try
    {
        istrm.open(ifname);
    }
    catch (const std::exception& ex)
    {
        return makeOFCondition(
            OFM_somirepr, ESOMI_JSONParseError, OF_error, (std::string("JSON document open error: ") + ex.what()).c_str());
    }

    return readJsonStream(istrm, fileformat, xfer, stopOnError);
}

}
}