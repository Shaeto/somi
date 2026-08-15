/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: src/xmlreader.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: Helper class for converting an XML document to DICOM file or data set (deep adaptation of dcmtk/libdcxml)
 *
 */

#include <somi/representation/xmlreader.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcswap.h>
#include <libxml/parser.h>
#include <somi/error.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oferror.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdio.h>
#include <string.h>
#include <exception>
#include <fstream>
#include <string>

#include "libxml/encoding.h"
#include "libxml/globals.h"
#include "libxml/valid.h"
#include "libxml/xmlstring.h"
#include "libxml/xmlversion.h"

makeOFConditionConst(EC_SOMI_XMLParseError, OFM_somirepr, ESOMI_XMLParseError, OF_error, "XML parse error");
makeOFConditionConst(
    EC_SOMI_XMLValidationFailure, OFM_somirepr, ESOMI_XMLValidationFailure, OF_error, "XML document validation failure");

namespace somi
{
namespace repr
{

static bool xmlIsBlankNodeOrComment(const xmlNode* node)
{
    if (xmlIsBlankNode(node))
        return true;
    return (0 == xmlStrcmp(node->name, OFreinterpret_cast(const xmlChar*, "comment")));
}


DicomXmlReader::DicomXmlReader() : EncodingHandler(NULL)
{
}


DicomXmlReader::~DicomXmlReader()
{
}

bool DicomXmlReader::convertUtf8ToCharset(const xmlChar* fromString, std::string& toString)
{
    bool result = false;
    if (EncodingHandler != NULL)
    {
        /* prepare input/output buffers */
        xmlBufferPtr fromBuffer = xmlBufferCreate();
        xmlBufferPtr toBuffer = xmlBufferCreate();
        xmlBufferCat(fromBuffer, fromString);
        /* convert character encoding of given string */
        result = (xmlCharEncOutFunc(EncodingHandler, toBuffer, fromBuffer) >= 0);
        if (result)
            toString = OFreinterpret_cast(const char*, xmlBufferContent(toBuffer));
        /* free allocated memory */
        xmlBufferFree(toBuffer);
        xmlBufferFree(fromBuffer);
    }
    return result;
}


OFCondition DicomXmlReader::checkNode(xmlNodePtr current, const char* name)
{
    OFCondition result = EC_Normal;
    /* check whether node is valid at all */
    if (current != NULL)
    {
        /* check whether node has expected name */
        if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, name)) != 0)
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_XMLParseError,
                OF_error,
                ((std::string) "document of the wrong type, was '" + reinterpret_cast<const char*>(current->name) + "', '"
                    + name + "' expected")
                    .c_str());
        }
    }
    else
    {
        result = makeOFCondition(OFM_somirepr,
            ESOMI_XMLParseError,
            OF_error,
            ((std::string) "document of the wrong type, '" + name + "' expected").c_str());
    }
    return result;
}


OFCondition DicomXmlReader::createNewElement(xmlNodePtr current, DcmElement*& newElem)
{
    OFCondition result = EC_IllegalCall;
    /* check whether node is valid */
    if (current != NULL)
    {
        /* get required information from XML element */
        xmlChar* elemTag = xmlGetProp(current, OFreinterpret_cast(const xmlChar*, "tag"));
        xmlChar* elemVR = xmlGetProp(current, OFreinterpret_cast(const xmlChar*, "vr"));
        /* convert tag string */
        DcmTagKey dcmTagKey;
        unsigned int group = 0xffff;
        unsigned int elem = 0xffff;
        /* make sure that "tag" attribute exists */
        if (elemTag == NULL)
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_XMLParseError,
                OF_error,
                ((std::string) "missing 'tag' attribute for node '" + reinterpret_cast<const char*>(current->name) + "'")
                    .c_str());
        }
        /* determine group and element number from "tag" */
        else if (sscanf(OFreinterpret_cast(char*, elemTag), "%x,%x", &group, &elem) == 2)
        {
            dcmTagKey.set(OFstatic_cast(Uint16, group), OFstatic_cast(Uint16, elem));
            DcmTag dcmTag(dcmTagKey);
            /* convert vr string */
            DcmVR dcmVR(OFreinterpret_cast(char*, elemVR));

            DcmEVR dcmEVR = dcmVR.getEVR();
            if (dcmEVR == EVR_UNKNOWN)
            {
#if 0
                /* check whether "vr" attribute exists */
                if (elemVR == NULL)
                {
                    DCMDATA_WARN("missing 'vr' attribute for " << dcmTag << ", using unknown VR");
                }
                else
                {
                    DCMDATA_WARN("invalid 'vr' attribute (" << elemVR
                                 << ") for " << dcmTag << ", using unknown VR");
                }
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
        else
        {
            result = makeOFCondition(OFM_somirepr,
                ESOMI_XMLParseError,
                OF_error,
                ((std::string) "invalid 'tag' attribute (" + reinterpret_cast<const char*>(elemTag) + ") for node '"
                    + reinterpret_cast<const char*>(current->name) + "'")
                    .c_str());
        }
        if (result.bad())
        {
            /* delete new element if an error occurred */
            delete newElem;
            newElem = NULL;
        }
        /* free allocated memory */
        xmlFree(elemTag);
        xmlFree(elemVR);
    }
    return result;
}


OFCondition DicomXmlReader::putElementContent(const xmlNodePtr current, DcmElement* element)
{
    OFCondition result = EC_Normal;
    /* check whether node and element are valid */
    if ((current != NULL) && (element != NULL))
    {
        DcmEVR dcmEVR = element->getVR();
        /* get the XML node content */
        xmlChar* elemVal = xmlNodeGetContent(current);
        xmlChar* attrVal = xmlGetProp(current, OFreinterpret_cast(const xmlChar*, "binary"));
        /* check whether node content is present */
        if (xmlStrcmp(attrVal, OFreinterpret_cast(const xmlChar*, "hidden")) == 0)
        {
            /* return an error unless the element is part of the file meta information */
            if (element->getGTag() != 0x0002)
                result = EC_MissingValue;
        }
        /* check whether node content is base64 encoded */
        else if (xmlStrcmp(attrVal, OFreinterpret_cast(const xmlChar*, "base64")) == 0)
        {
            Uint8* data = NULL;
            const size_t length = OFStandard::decodeBase64(OFreinterpret_cast(char*, elemVal), data);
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
        /* check whether node content is stored in a file */
        else if (xmlStrcmp(attrVal, OFreinterpret_cast(const xmlChar*, "file")) == 0)
        {
            if (xmlStrlen(elemVal) > 0)
            {
                const char* filename = OFreinterpret_cast(char*, elemVal);
                /* try to open binary file */
                FILE* f = fopen(filename, "rb");
                if (f != NULL)
                {
                    /* determine filesize */
                    const size_t fileSize = OFStandard::getFileSize(filename);
                    size_t buflen = fileSize;
                    /* if odd then make even (DICOM requires even length values) */
                    if (buflen & 1)
                        buflen++;
                    Uint8* buf = NULL;
                    /* create buffer of OB or OW data */
                    if (dcmEVR == EVR_OW)
                    {
                        Uint16* buf16 = NULL;
                        result = element->createUint16Array(OFstatic_cast(Uint32, buflen / 2), buf16);
                        buf = OFreinterpret_cast(Uint8*, buf16);
                    }
                    else
                        result = element->createUint8Array(OFstatic_cast(Uint32, buflen), buf);
                    if (result.good())
                    {
                        /* read binary file into the buffer */
                        if (fread(buf, 1, OFstatic_cast(size_t, fileSize), f) != fileSize)
                        {
                            result = makeOFCondition(OFM_somirepr,
                                ESOMI_XMLCorruptedData,
                                OF_error,
                                ((std::string) "cannot read binary data file: " + filename + ": "
                                    + OFStandard::getLastSystemErrorCode().message())
                                    .c_str());
                        }
                        else if (dcmEVR == EVR_OW)
                        {
                            /* swap 16 bit OW data (if necessary) */
                            swapIfNecessary(
                                gLocalByteOrder, EBO_LittleEndian, buf, OFstatic_cast(Uint32, buflen), sizeof(Uint16));
                        }
                    }
                    fclose(f);
                }
                else
                {
                    result = makeOFCondition(OFM_somirepr,
                        ESOMI_XMLInvalidTag,
                        OF_error,
                        ((std::string) "cannot open binary data file: " + filename).c_str());
                }
            }
            else
            {
                // DCMDATA_WARN("filename for element " << element->getTag() << " is missing, empty element inserted");
            }
        }
        else
        {
            std::string dicomVal;
            /* convert character set from UTF-8 (for specific VRs only) */
            if (element->isAffectedBySpecificCharacterSet() && (xmlStrlen(elemVal) > 0)
                && convertUtf8ToCharset(elemVal, dicomVal))
            {
                result = element->putOFStringArray(dicomVal);
            }
            else
            {
                /* set the value of the newly created element */
                result = element->putString(OFreinterpret_cast(char*, elemVal));
            }
        }
        /* free allocated memory */
        xmlFree(elemVal);
        xmlFree(attrVal);
    }
    else
        result = EC_IllegalCall;
    return result;
}


OFCondition DicomXmlReader::parseElement(DcmItem* dataset, xmlNodePtr current)
{
    DcmElement* newElem = NULL;
    /* create new DICOM element from XML element */
    OFCondition result = createNewElement(current, newElem);
    if (result.good())
    {
        /* retrieve specific character set (only on main dataset level) */
        if ((EncodingHandler == NULL) && (dataset->ident() == EVR_dataset) && (newElem->getTag() == DCM_SpecificCharacterSet))
        {
            const char* encString = NULL;
            xmlChar* elemVal = xmlNodeGetContent(current);
            /* check for known character set */
            if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 6")) == 0)
                encString = "UTF-8";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 192")) == 0)
                encString = "UTF-8";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 100")) == 0)
                encString = "ISO-8859-1";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 101")) == 0)
                encString = "ISO-8859-2";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 109")) == 0)
                encString = "ISO-8859-3";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 110")) == 0)
                encString = "ISO-8859-4";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 144")) == 0)
                encString = "ISO-8859-5";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 127")) == 0)
                encString = "ISO-8859-6";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 126")) == 0)
                encString = "ISO-8859-7";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 138")) == 0)
                encString = "ISO-8859-8";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 148")) == 0)
                encString = "ISO-8859-9";
            else if (xmlStrcmp(elemVal, OFreinterpret_cast(const xmlChar*, "ISO_IR 203")) == 0)
                encString = "ISO-8859-15";
            else if (xmlStrlen(elemVal) > 0)
            {
                // DCMDATA_WARN("character set '" << elemVal << "' not supported");
            }
            if (encString != NULL)
            {
                /* find appropriate encoding handler */
                EncodingHandler = xmlFindCharEncodingHandler(encString);
            }
            xmlFree(elemVal);
        }
        /* set the element value */
        result = putElementContent(current, newElem);
        /* insert the new element into the dataset */
        if (result.good())
            result = dataset->insert(newElem, true /*replaceOld*/);
        if (result.bad())
        {
            /* delete element if insertion or putting the value failed */
            delete newElem;
        }
    }
    return result;
}

OFCondition DicomXmlReader::parseSequence(
    DcmSequenceOfItems* sequence, xmlNodePtr current, E_TransferSyntax xfer, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    if (sequence != NULL)
    {
        /* ignore blank (empty or whitespace only) nodes */
        while ((current != NULL) && xmlIsBlankNodeOrComment(current))
            current = current->next;
        while (current != NULL)
        {
            /* ignore non-item nodes */
            if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "item")) == 0)
            {
                /* create new sequence item */
                DcmItem* newItem = new DcmItem();
                if (newItem != NULL)
                {
                    sequence->insert(newItem);
                    /* proceed parsing the item content */
                    result = parseDataSet(newItem, current->xmlChildrenNode, xfer, stopOnError);
                }
            }
            else if (!xmlIsBlankNodeOrComment(current))
            {
                // DCMDATA_WARN("unexpected node '" << current->name << "', 'item' expected, skipping");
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
            /* proceed with next node */
            current = current->next;
        }
    }
    else
        result = EC_IllegalCall;
    return result;
}


OFCondition DicomXmlReader::parsePixelSequence(DcmPixelSequence* sequence, xmlNodePtr current, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    if (sequence != NULL)
    {
        /* ignore blank (empty or whitespace only) nodes */
        while ((current != NULL) && xmlIsBlankNodeOrComment(current))
            current = current->next;
        while (current != NULL)
        {
            /* ignore non-pixel-item nodes */
            if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "pixel-item")) == 0)
            {
                /* create new pixel item */
                DcmPixelItem* newItem = new DcmPixelItem(DCM_PixelItemTag);
                if (newItem != NULL)
                {
                    sequence->insert(newItem);
                    /* put pixel data into the item */
                    result = putElementContent(current, newItem);
                }
            }
            else if (!xmlIsBlankNodeOrComment(current))
            {
                // DCMDATA_WARN("unexpected node '" << current->name << "', 'pixel-item' expected, skipping");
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
            /* proceed with next node */
            current = current->next;
        }
    }
    else
        result = EC_IllegalCall;
    return result;
}


OFCondition DicomXmlReader::parseMetaHeader(DcmMetaInfo* metainfo, xmlNodePtr current, const bool parse, const bool stopOnError)
{
    /* check for valid node and correct name */
    OFCondition result = checkNode(current, "meta-header");
    if (result.good() && parse)
    {
        /* get child nodes */
        current = current->xmlChildrenNode;
        while (current != NULL)
        {
            /* ignore non-element nodes */
            if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "element")) == 0)
                result = parseElement(metainfo, current);
            else if (!xmlIsBlankNodeOrComment(current))
            {
                // DCMDATA_WARN("unexpected node '" << current->name << "', 'element' expected, skipping");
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
            /* proceed with next node */
            current = current->next;
        }
    }
    return result;
}


OFCondition DicomXmlReader::parseDataSet(DcmItem* dataset, xmlNodePtr current, E_TransferSyntax xfer, const bool stopOnError)
{
    OFCondition result = EC_Normal;
    /* ignore blank (empty or whitespace only) nodes */
    while ((current != NULL) && xmlIsBlankNodeOrComment(current))
        current = current->next;
    while (current != NULL)
    {
        /* ignore non-element/sequence nodes */
        if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "element")) == 0)
            result = parseElement(dataset, current);
        else if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "sequence")) == 0)
        {
            DcmElement* newElem = NULL;
            /* create new sequence element */
            if (createNewElement(current, newElem).good())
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
                                result = parsePixelSequence(sequence, current->xmlChildrenNode, stopOnError);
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
                            result = parseSequence(
                                OFstatic_cast(DcmSequenceOfItems*, newElem), current->xmlChildrenNode, xfer, stopOnError);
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
        else if (!xmlIsBlankNodeOrComment(current))
        {
            // DCMDATA_WARN("unexpected node '" << current->name << "', skipping");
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
        /* proceed with next node */
        current = current->next;
    }
    return result;
}


OFCondition DicomXmlReader::validateXmlDocument(xmlDocPtr doc)
{
    OFCondition result = EC_Normal;

    /* create context for document validation */
    xmlValidCtxt cvp;
    memset(&cvp, 0, sizeof(cvp));

    /* validate the document */
    const int valid = xmlValidateDocument(&cvp, doc);

    if (!valid)
    {
        result = EC_XMLValidationFailure;
    }
    return result;
}

OFCondition DicomXmlReader::readXmlDocument(xmlDocPtr doc,
    DcmFileFormat& fileformat,
    E_TransferSyntax& xfer,
    const bool metaInfo,
    const bool checkNamespace,
    const bool validateDocument,
    const bool stopOnError)
{
    OFCondition result = EC_Normal;
    xfer = EXS_Unknown;

    if (doc != NULL)
    {
        /* validate document */
        if (validateDocument)
            result = validateXmlDocument(doc);
        if (result.good())
        {
            /* check whether the document is of the right kind */
            xmlNodePtr current = xmlDocGetRootElement(doc);
            if (current != NULL)
            {
                /* check namespace declaration (if required) */
                if (!checkNamespace
                    || (xmlSearchNsByHref(doc, current, OFreinterpret_cast(const xmlChar*, DCMTK_XML_NAMESPACE_URI)) != NULL))
                {
                    /* check whether to parse a "file-format" or "data-set" */
                    if (xmlStrcmp(current->name, OFreinterpret_cast(const xmlChar*, "file-format")) == 0)
                    {
                        current = current->xmlChildrenNode;
                        /* ignore blank (empty or whitespace only) nodes */
                        while ((current != NULL) && xmlIsBlankNodeOrComment(current))
                            current = current->next;
                        /* parse/skip "meta-header" */
                        result = parseMetaHeader(fileformat.getMetaInfo(), current, metaInfo /*parse*/, stopOnError);
                        if (result.good())
                        {
                            current = current->next;
                            /* ignore blank (empty or whitespace only) nodes */
                            while ((current != NULL) && xmlIsBlankNodeOrComment(current))
                                current = current->next;
                        }
                    }
                    /* there should always be a "data-set" node */
                    if (result.good())
                    {
                        /* parse "data-set" */
                        result = checkNode(current, "data-set");
                        if (result.good())
                        {
                            /* determine stored transfer syntax */
                            xmlChar* xferUID = xmlGetProp(current, OFreinterpret_cast(const xmlChar*, "xfer"));
                            if (xferUID != NULL)
                                xfer = DcmXfer(OFreinterpret_cast(char*, xferUID)).getXfer();
                            result = parseDataSet(fileformat.getDataset(), current->xmlChildrenNode, xfer, stopOnError);
                            /* free allocated memory */
                            xmlFree(xferUID);
                        }
                    }
                }
                else
                {
                    result = makeOFCondition(
                        OFM_somirepr, ESOMI_XMLParseError, OF_error, "document has wrong type, dcmtk namespace not found");
                }
            }
            else
            {
                result = makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, "document is empty");
            }
        }
    }
    else
    {
        result = makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, "could not parse document");
    }

    return result;
}

OFCondition DicomXmlReader::readXmlStream(std::istream& is,
    DcmFileFormat& fileformat,
    E_TransferSyntax& xfer,
    const bool metaInfo,
    const bool checkNamespace,
    const bool validateDocument,
    const bool stopOnError)
{
    OFCondition result = EC_Normal;

    xmlDocPtr doc = nullptr;

#ifdef LIBXML_PUSH_ENABLED
    // if enabled use libxml2 push interface

    char chars[4096];
    xmlParserCtxtPtr ctxt = nullptr;

    try
    {
        is.read(chars, 4);
        int read_len = static_cast<int>(is.gcount());
        if (read_len > 0)
        {
            ctxt = xmlCreatePushParserCtxt(NULL, NULL, chars, read_len, NULL);

            if (ctxt)
            {
                while (is)
                {
                    is.read(chars, sizeof(chars));

                    read_len = static_cast<int>(is.gcount());
                    if (read_len > 0)
                        xmlParseChunk(ctxt, chars, read_len, 0);
                    else
                        break;
                }
                xmlParseChunk(ctxt, chars, 0, 1);
                doc = ctxt->myDoc;
                xmlFreeParserCtxt(ctxt);
            }
            else
            {
                return makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, "xmlCreatePushParserCtxt failed");
            }
        }
        else
        {
            return makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, "not an XML document (too short)");
        }
    }
    catch (const std::exception& ex)
    {
        if (ctxt)
            xmlFreeParserCtxt(ctxt);

        return makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, ex.what());
    }
#else
    /* no push interface, so, build an XML tree from the memory */

    char chars[4096];
    std::string xmlData;

    try
    {
        while (is)
        {
            is.read(chars, sizeof(chars));

            read_len = is.gcount();
            if (read_len > 0)
                xmlData.append(chars, read_len);
            else
                break;
        }
    }
    catch (const std::exception& ex)
    {
        return makeOFCondition(OFM_somirepr, ESOMI_XMLParseError, OF_error, ex.what());
    }

    doc = xmlParseMemory(xmlData.c_str(), xmlData.size());
#endif

    result = readXmlDocument(doc, fileformat, xfer, metaInfo, checkNamespace, validateDocument, stopOnError);

    if (doc)
    {
        /* free allocated memory */
        xmlFreeDoc(doc);
    }

    return result;
}

OFCondition DicomXmlReader::readXmlFile(const char* ifname,
    DcmFileFormat& fileformat,
    E_TransferSyntax& xfer,
    const bool metaInfo,
    const bool checkNamespace,
    const bool validateDocument,
    const bool stopOnError)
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
        return makeOFCondition(OFM_somirepr,
            ESOMI_XMLParseError,
            OF_error,
            ((std::string) "XML document '" + ifname + "' open error: " + ex.what()).c_str());
    }

    return readXmlStream(istrm, fileformat, xfer, metaInfo, checkNamespace, validateDocument, stopOnError);
}

}
}