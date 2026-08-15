/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: include/somi/representation/jsonreader.h
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: Helper class for converting a JSON document to DICOM file or data set (deep adaptation of dcmtk/libdcxml)
 *
 */

#ifndef NSSOMI_REPR_JSON_READER_H
#define NSSOMI_REPR_JSON_READER_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcspchrs.h>

#include <json/value.h>

class DcmElement;
class DcmItem;
class DcmSequenceOfItems;
class DcmPixelSequence;
class DcmFileFormat;

const unsigned short ESOMI_JSONParseError = 1;
const unsigned short ESOMI_JSONValidationFailure = 2;
const unsigned short ESOMI_JSONCorruptedData = 3;
const unsigned short ESOMI_JSONInvalidTag = 4;

extern const OFConditionConst EC_SOMI_JSONParseError;
extern const OFConditionConst EC_SOMI_JSONValidationFailure;

namespace somi
{
namespace repr
{

/** Helper class that provides methods for parsing an JSON document in the format
 *  produced by dcm2json into a DICOM dataset.
 */
class DicomJsonReader
{
public:
    /// constructor;
    DicomJsonReader();

    /// destructor;
    virtual ~DicomJsonReader();

    /** read a JSON file containing a DICOM dataset in the format produced
     *  by dcm2json, and convert it into a DICOM file
     *  @param ifname name of the JSON file to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed JSON content
     *  @param xfer output parameter indicating the transfer syntax to which the JSON file was parsed
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readJsonFile(const char* ifname, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError);

    /** read a JSON stream containing a DICOM dataset in the format produced
     *  by dcm2json, and convert it into a DICOM file
     *  @param is stream containing JSON data to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed JSON content
     *  @param xfer output parameter indicating the transfer syntax to which the JSON file was parsed
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readJsonStream(std::istream& is, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError);

    /** read a JSON document containing a DICOM dataset and convert it into a DICOM file
     *  @param is stream containing JSON data to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed JSON content
     *  @param xfer output parameter indicating the transfer syntax to which the JSON file was parsed
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readJsonDocument(
        const Json::Value& doc, DcmFileFormat& fileformat, E_TransferSyntax& xfer, const bool stopOnError);

private:
    /** convert from UTF-8 to the current DICOM character set
     *  @param fromString input string
     *  @param toString output string
     *  @return EC_Normal upon success, an error code otherwise
     */
    bool convertUtf8ToCharset(const std::string& fromString, std::string& toString);

    /** create a new, empty DICOM element corresponding to the given JSON node pointer
     *  @param current pointer to current JSON node
     *  @param newElem
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition createNewElement(const Json::ValueConstIterator& current, DcmElement*& newElem);

    /** parse an attribute value and store it in the given DICOM element
     *  @param current pointer to current JSON node
     *  @param element attribute value stored in this element
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition putElementContent(const Json::Value& current, DcmElement* element);

    /** parse a DICOM element that is not a sequence
     *  @param metainfo metaheader stored in this parameter
     *  @param dataset
     *  @param current pointer to current JSON node
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseElement(DcmMetaInfo* metainfo, DcmItem* dataset, const Json::ValueConstIterator& current);

    /** parse a DICOM sequence
     *  @param sequence
     *  @param current pointer to current JSON node
     *  @param xfer transfer syntax in which the JSON file is read
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseSequence(
        DcmSequenceOfItems* sequence, const Json::ValueConstIterator& current, E_TransferSyntax xfer, const bool stopOnError);

    /** parse a DICOM pixel sequence of a compressed image files
     *  @param sequence
     *  @param current pointer to current JSON node
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parsePixelSequence(DcmPixelSequence* sequence, const Json::ValueConstIterator& current, const bool stopOnError);

    /** parse the dataset part of an JSON file containing a DICOM file or a DICOM dataset.
     *  @param metainfo metaheader stored in this parameter
     *  @param dataset dataset stored in this parameter
     *  @param current pointer to current JSON node
     *  @param xfer transfer syntax in which the JSON file is read
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseDataSet(
        DcmMetaInfo* metainfo, DcmItem* dataset, const Json::Value& current, E_TransferSyntax xfer, const bool stopOnError);

    /** validate the content of 00080005 tag and initialize charset encoding handler
     */
    OFCondition initCharacterEncoding(const Json::Value& doc);

    /// stores reference to character encoding handler
    DcmSpecificCharacterSet EncodingHandler_;
};

}
}
#endif