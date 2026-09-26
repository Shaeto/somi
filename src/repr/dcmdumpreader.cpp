/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: src/repr/dcmdumpreader.cpp
 *
 *  @author: Eugene Nikulin
 *
 *  @brief: Helper class for converting a DcmDump to DICOM file or data set (adaptation of dcmtk/dump2dcm)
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
#include <somi/error.h>
#include <somi/representation/dcmdumpreader.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdirrec.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcstack.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

const unsigned short ESOMI_DUMPParseError = 1;
makeOFConditionConst(EC_SOMI_DUMPParseError, OFM_somirepr, ESOMI_DUMPParseError, OF_error, "DUMP parse error");

namespace somi
{
namespace repr
{

#define DCM_DumpCommentChar '#'
#define DCM_DumpTagDelim ')'
#define DCM_DumpOpenString '['
#define DCM_DumpCloseString ']'
#define DCM_DumpOpenDescription '('
#define DCM_DumpOpenFile '<'
#define DCM_DumpCloseFile '>'

OFCondition DicomDumpReader::readDumpFile(
    const char* ifname, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError /*= false*/)
{
    if (!ifname)
        return EC_IllegalCall;

    std::ifstream istrm;

    istrm.open(ifname);
    if (!istrm.is_open())
    {
        return makeOFCondition(OFM_somirepr, ESOMI_DUMPParseError, OF_error, ((std::string) "File open: " + ifname).c_str());
    }

    return readDumpStream(istrm, fileformat, xfer, stopOnError);
}

template<class it>
static DcmTagKey parseTag(it& begin, const it& end)
{
    // remove space
    begin = std::find_if(begin,
        end,
        [](unsigned char c)
        {
            return !std::isspace(c);
        });

    auto p = std::find(begin, end, DCM_DumpTagDelim);
    if (*begin == DCM_DumpOpenDescription && p != end)
    {
        unsigned int g, e;
        if (sscanf(&*begin, "(%x,%x)", &g, &e) == 2)
        {
            begin = ++p;
            return { OFstatic_cast(Uint16, g), OFstatic_cast(Uint16, e) };
        }
    }

    throw std::runtime_error("No Tag found");
}

template<class it>
static DcmEVR parseVR(it& begin, const it& end)
{
    // remove space
    begin = std::find_if(begin,
        end,
        [](unsigned char c)
        {
            return !std::isspace(c);
        });

    if (begin == end)
        return EVR_UNKNOWN;
    auto c1 = *begin++;

    if (begin == end)
        return EVR_UNKNOWN;
    auto c2 = *begin++;

    // Are there two upper characters?
    if (std::isupper(c1) && std::isupper(c2))
    {
        char c_vr[3] = { 0 };
        c_vr[0] = c1;
        c_vr[1] = c2;
        // Convert to VR
        DcmVR dcmVR(c_vr);
        return dcmVR.getEVR();
    }
    else if ((c1 == 'p') && (c2 == 'i'))
    {
        return EVR_pixelItem;
    }
    else if (((c1 == 'o') && (c2 == 'x')) || ((c1 == 'x') && (c2 == 's')) || ((c1 == 'n') && (c2 == 'a'))
        || ((c1 == 'u') && (c2 == 'p')))
    {
        // swallow internal VRs
        return EVR_UNKNOWN;
    }
    // dcmdump uses "??" in case of "Unknown Tag & Data" and implicit VR
    else if ((c1 == '?') && (c2 == '?'))
    {
        return EVR_UNKNOWN;
    }

    return EVR_UNKNOWN;
}

template<class it>
static std::string parseValue(it& begin, const it& end, DcmEVR& vr, const DcmTagKey& tagkey)
{
    // remove space
    auto p = std::find_if(begin,
        end,
        [](unsigned char c)
        {
            return !std::isspace(c);
        });

    switch (*p)
    {
        case DCM_DumpOpenString:
        {
            // search last close bracket in a line
            // no bracket structure will be considered
            auto p1 = std::find_if(std::reverse_iterator(end),
                std::reverse_iterator(p),
                [](unsigned char c)
                {
                    return c == DCM_DumpCloseString;
                });

            if (p1 == std::reverse_iterator(p))
            {
                throw std::runtime_error("Invalid Value");
            }

            begin = p1.base() + 1;
            return { &*(p + 1), &*(p1) };
        }
        case DCM_DumpOpenDescription:
            /* need to distinguish VR=AT from description field */
            /* NB: if the VR is unknown this workaround will not succeed */

            if (vr == EVR_AT)
            {
                auto p1 = std::find_if(std::reverse_iterator(end),
                    std::reverse_iterator(p),
                    [](unsigned char c)
                    {
                        return c == DCM_DumpTagDelim;
                    });

                if (p1 != std::reverse_iterator(p) && (p1.base() - p) >= 11)
                {
                    // (gggg,eeee) allow non-significant spaces
                    // char* pv = s;
                    DcmTagKey tag = parseTag(p, end);
                    // (parseTag(pv, tag))   // check for valid tag format
                    //{
                    //    value = new char[len + 1];
                    //    OFStandard::strlcpy(value, s, len + 1);
                    //    stripWhitespace(value);
                    //}
                    // else
                    //  ok = false;   // skip description
                }
                // else
                //   ok = false;   // skip description
            }
            /* need to distinguish pixel sequence */
            else if ((tagkey == DCM_PixelData) && (vr == EVR_OB))
            {
                if (strncmp(&*p + 1, "PixelSequence", 13) == 0)
                    vr = EVR_pixelSQ;
            }

            break;
        case DCM_DumpOpenFile:
            throw std::runtime_error("Currently not supported");
        case DCM_DumpCommentChar:
            return {};
        default:
        {
            // search comment
            auto p1 = std::find_if(p,
                end,
                [](unsigned char c)
                {
                    return c == DCM_DumpCommentChar;
                });

            // strip trailing whitespace
            auto p2 = std::find_if(std::reverse_iterator(p1),
                std::reverse_iterator(p),
                [](unsigned char c)
                {
                    return !std::isspace(c);
                });

            begin = p2.base() + 1;

            return { &*(p), &*(p2.base()) };
        }
    }

    return {};
}

static OFCondition insertIntoSet(
    DcmStack& stack, const E_TransferSyntax xfer, const DcmTagKey& tagkey, const DcmEVR& vr, const char* value)
{
    // insert new element into dataset or metaheader

    OFCondition l_error = EC_Normal;
    OFCondition newElementError = EC_Normal;

    if (stack.empty())
        l_error = EC_CorruptedData;

    if (l_error == EC_Normal)
    {
        std::unique_ptr<DcmElement> newElement;
        DcmObject* topOfStack = stack.top();

        // convert tagkey to tag including VR
        DcmTag tag(tagkey);
        DcmVR dcmvr(vr);

        const DcmEVR tagvr = tag.getEVR();
        /* check VR and consider various special cases */
        if (tagvr != vr && vr != EVR_UNKNOWN && tagvr != EVR_UNKNOWN
            && (tagkey != DCM_LUTData || (vr != EVR_US && vr != EVR_SS && vr != EVR_OW))
            && (tagkey != DCM_PixelData || (vr != EVR_OB && vr != EVR_OW && vr != EVR_pixelSQ))
            && (tagvr != EVR_xs || (vr != EVR_US && vr != EVR_SS))
            && ((tagvr != EVR_ox && tagvr != EVR_px) || (vr != EVR_OB && vr != EVR_OW))
            && (tagvr != EVR_na || vr != EVR_pixelItem))
        {
            /*
            OFLOG_WARN(dump2dcmLogger, "Tag " << tag << " with wrong VR '"
                << dcmvr.getVRName() << "' found, correct is '"
                << tag.getVR().getVRName() << "'");
                */
        }
        else if ((tagvr == EVR_UNKNOWN) && (vr == EVR_UNKNOWN))
        {
            /*
            OFLOG_WARN(dump2dcmLogger, "VR of Tag " << tag << " is unknown, "
                << "using 'UN' for this data element");
                */
        }

        if (vr != EVR_UNKNOWN)
            tag.setVR(dcmvr);
        const DcmEVR newTagVR = tag.getEVR();

        // create new element (special handling for pixel sequence and item)
        if (newTagVR == EVR_pixelSQ)
            newElement.reset(new DcmPixelData(tag));
        else if (newTagVR == EVR_pixelItem)
            newElement.reset(new DcmPixelItem(DCM_PixelItemTag));
        else
        {
            DcmElement* newElementPtr = nullptr;
            newElementError = DcmItem::newDicomElementWithVR(newElementPtr, tag);
            if (newElementError.good())
                newElement.reset(newElementPtr);
        }

        if (newElementError == EC_Normal)
        {
            // tag describes an element
            if (!newElement)
            {
                // Tag was ambiguous - should never happen according to the current implementation of newDicomElement()
                l_error = EC_InvalidVR;
            }
            else
            {
                // check for uncompressed pixel data (i.e. no pixel sequence present)
                if (tagkey == DCM_PixelData && (newTagVR == EVR_OB || newTagVR == EVR_OW))
                    OFstatic_cast(DcmPixelData*, newElement.get())->setNonEncapsulationFlag(true /*alwaysUnencapsulated*/);
                // fill value
                if (value && value[0])
                {
                    if (value[0] == '=' && (newTagVR == EVR_OB || newTagVR == EVR_OW || newTagVR == EVR_pixelItem))
                    {
                        /*
                         * Special case handling for OB, OW and pixel item data.
                         * Allow a value beginning with a '=' character to represent
                         * a file containing data to be used as the attribute value.
                         * A '=' character is not a normal value since OB and OW values
                         * must be written as multivalued hexadecimal (e.g. "00\ff\0d\8f");
                         */
                        // l_error = putFileContentsIntoElement(newElement, value + 1);
                        l_error = EC_UnsupportedEncoding;
                    }
                    else
                    {
                        l_error = newElement->putString(value);
                    }
                }

                // insert element into hierarchy
                if (l_error == EC_Normal)
                {
                    switch (topOfStack->ident())
                    {
                        case EVR_item:
                        case EVR_dirRecord:
                        case EVR_dataset:
                        case EVR_metainfo:
                        {
                            DcmItem* item = OFstatic_cast(DcmItem*, topOfStack);
                            l_error = item->insert(newElement.get());
                            if (l_error.bad())
                                return l_error;
                            DcmElement* newElementPtr = newElement.release();
                            // special handling for pixel sequence
                            if (newTagVR == EVR_pixelSQ)
                            {
                                DcmPixelSequence* pixelSeq = new DcmPixelSequence(DCM_PixelSequenceTag);
                                if (pixelSeq != NULL)
                                {
                                    OFstatic_cast(DcmPixelData*, newElementPtr)
                                        ->putOriginalRepresentation(xfer, NULL, pixelSeq);
                                    stack.push(pixelSeq);
                                }
                            }
                            else if (newElementPtr->ident() == EVR_SQ)
                                stack.push(newElementPtr);
                        }
                        break;
                        case EVR_pixelSQ:
                            if (newTagVR == EVR_pixelItem)
                            {
                                DcmPixelSequence* pixelSeq = OFstatic_cast(DcmPixelSequence*, topOfStack);
                                pixelSeq->insert(OFstatic_cast(DcmPixelItem*, newElement.release()));
                            }
                            else
                                l_error = EC_InvalidTag;
                            break;
                        default:
                            l_error = EC_InvalidTag;
                            break;
                    }
                }
            }
        }
        else if (newElementError == EC_SequEnd)
        {
            // pop stack if stack object was a sequence
            if (topOfStack->ident() == EVR_SQ || topOfStack->ident() == EVR_pixelSQ)
                stack.pop();
            else
                l_error = EC_InvalidTag;
        }
        else if (newElementError == EC_ItemEnd)
        {
            // pop stack if stack object was an item
            switch (topOfStack->ident())
            {
                case EVR_item:
                case EVR_dirRecord:
                case EVR_dataset:
                case EVR_metainfo:
                    stack.pop();
                    break;

                default:
                    l_error = EC_InvalidTag;
                    break;
            }
        }
        else if (newElementError == EC_InvalidTag)
        {
            if (tag == DCM_Item)
            {
                DcmItem* item = NULL;
                if (topOfStack->getTag() == DCM_DirectoryRecordSequence)
                {
                    // an Item must be pushed to the stack
                    item = new DcmDirectoryRecord(tag, 0);
                    OFstatic_cast(DcmSequenceOfItems*, topOfStack)->insert(item);
                    stack.push(item);
                }
                else if (topOfStack->ident() == EVR_SQ)
                {
                    // an item must be pushed to the stack
                    item = new DcmItem(tag);
                    OFstatic_cast(DcmSequenceOfItems*, topOfStack)->insert(item);
                    stack.push(item);
                }
                else
                    l_error = EC_InvalidTag;
            }
            else
                l_error = EC_InvalidTag;
        }
        else
            l_error = EC_InvalidTag;
    }

    return l_error;
}


OFCondition DicomDumpReader::readDumpStream(
    std::istream& is, DcmFileFormat& fileformat, E_TransferSyntax& xfer, bool stopOnError /*= false*/)
{
    std::string line;

    int lineNumber = 0;

    DcmStack metaheaderStack;
    DcmStack datasetStack;
    xfer = EXS_Unknown;

    if (fileformat.getMetaInfo())
    {
        metaheaderStack.push(fileformat.getMetaInfo());
    }
    if (fileformat.getDataset())
    {
        datasetStack.push(fileformat.getDataset());
    }

    while (std::getline(is, line))
    {
        ++lineNumber;

        try
        {
            const auto end = line.cend();

            // ignore empty lines and comment lines
            auto cur = std::find_if(line.cbegin(),
                end,
                [](unsigned char c)
                {
                    return !std::isspace(c);
                });

            if (cur == end || *cur == DCM_DumpCommentChar)
                continue;

            // parse tag an the line
            DcmTagKey tagkey = parseTag(cur, end);

            // parse optional VR
            DcmEVR vr = parseVR(cur, end);

            // parse optional value
            std::string value = parseValue(cur, end, vr, tagkey);

            // insert new element that consists of tag, VR, and value
            OFCondition l_error = EC_Normal;
            if (tagkey.getGroup() == 0x0002)
            {
                if (fileformat.getMetaInfo())
                {
                    l_error = insertIntoSet(metaheaderStack, xfer, tagkey, vr, value.c_str());
                    // check for transfer syntax in meta-header
                    if ((tagkey == DCM_TransferSyntaxUID) && (xfer == EXS_Unknown))
                    {
                        const char* xferUID;
                        // use resolved value (UID)
                        if (fileformat.getMetaInfo()->findAndGetString(DCM_TransferSyntaxUID, xferUID).good())
                            xfer = DcmXfer(xferUID).getXfer();
                    }
                }
            }
            else
                l_error = insertIntoSet(datasetStack, xfer, tagkey, vr, value.c_str());

            if (l_error.bad())
            {
                return l_error;
            }
        }
        catch (const std::runtime_error& e)
        {
            if (stopOnError)
            {
                return makeOFCondition(OFM_somirepr,
                    ESOMI_DUMPParseError,
                    OF_error,
                    ((std::string) "Parse error in line " + std::to_string(lineNumber) + ": " + e.what()).c_str());
            }
        }
    }

    // test blocking structure
    if (fileformat.getMetaInfo() && metaheaderStack.card() != 1)
    {
        return makeOFCondition(OFM_somirepr, ESOMI_DUMPParseError, OF_error, "Parse error : Block Error in metaheader");
    }

    if (datasetStack.card() != 1)
    {
        return makeOFCondition(OFM_somirepr, ESOMI_DUMPParseError, OF_error, "Parse error : Block Error in dataset");
    }

    return EC_Normal;
}

}
}