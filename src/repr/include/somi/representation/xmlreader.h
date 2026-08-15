/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: include/somi/representation/xmlreader.h
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: Helper class for converting an XML document to DICOM file or data set (deep adaptation of dcmtk/libdcxml)
 *
 */

#ifndef NSSOMI_REPR_XML_READER_H
#define NSSOMI_REPR_XML_READER_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/dcmdata/dcxfer.h>

#ifdef __ibmxl__
// IBM xlC defines __GNUC__ but does not support the GNUC extension
// __attribute__ ((format (printf, 2, 3))).
// This avoids a compiler warning in <libxml/parser.h>.
#define LIBXML_ATTR_FORMAT(fmt, args)
#endif

// The libxml library also uses unicode. So we have to reuse some
// workarounds for the ICU library here as well.
// The type char16_t is only supported since C++11.
#ifndef HAVE_CHAR16_T
#define UCHAR_TYPE uint16_t
#endif

// If U_NOEXCEPT is not defined, ICU falls back to NOEXCEPT.
#ifndef HAVE_CXX11
#define U_NOEXCEPT
#endif

// forward declarations to minimize the libxml2 header files needed here
typedef struct _xmlCharEncodingHandler xmlCharEncodingHandler;
typedef xmlCharEncodingHandler* xmlCharEncodingHandlerPtr;
typedef struct _xmlNode xmlNode;
typedef xmlNode* xmlNodePtr;
typedef struct _xmlDoc xmlDoc;
typedef xmlDoc* xmlDocPtr;

#include <libxml/xmlstring.h>

const unsigned short ESOMI_XMLParseError = 1;
const unsigned short ESOMI_XMLValidationFailure = 2;
const unsigned short ESOMI_XMLCorruptedData = 3;
const unsigned short ESOMI_XMLInvalidTag = 4;

extern const OFConditionConst EC_SOMI_XMLParseError;
extern const OFConditionConst EC_SOMI_XMLValidationFailure;

class DcmElement;
class DcmItem;
class DcmSequenceOfItems;
class DcmPixelSequence;
class DcmMetaInfo;
class DcmFileFormat;

namespace somi
{
namespace repr
{

/** Helper class that provides methods for parsing an XML document in the format
 *  produced by dcm2xml into a DICOM dataset.
 */
class DicomXmlReader
{
public:
    /// constructor;
    DicomXmlReader();

    /// destructor;
    virtual ~DicomXmlReader();

    /** read an XML file containing a DICOM dataset in the format produced
     *  by dcm2xml, and convert it into a DICOM file
     *  @param ifname name of the XML file to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed XML content
     *  @param xfer output parameter indicating the transfer syntax to which the XML file was parsed
     *  @param metaInfo if true, metaheader attributes are read from the XML file, otherwise they are ignored
     *  @param checkNamespace if true, check XML namespace in document root
     *  @param validateDocument if true, validate the XML document after parsing
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readXmlFile(const char* ifname,
        DcmFileFormat& fileformat,
        E_TransferSyntax& xfer,
        const bool metaInfo,
        const bool checkNamespace,
        const bool validateDocument,
        const bool stopOnError);

    /** read an XML stream containing a DICOM dataset in the format produced
     *  by dcm2xml, and convert it into a DICOM file
     *  @param is stream containing XML data to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed XML content
     *  @param xfer output parameter indicating the transfer syntax to which the XML file was parsed
     *  @param metaInfo if true, metaheader attributes are read from the XML file, otherwise they are ignored
     *  @param checkNamespace if true, check XML namespace in document root
     *  @param validateDocument if true, validate the XML document after parsing
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readXmlStream(std::istream& is,
        DcmFileFormat& fileformat,
        E_TransferSyntax& xfer,
        const bool metaInfo,
        const bool checkNamespace,
        const bool validateDocument,
        const bool stopOnError);

    /** read an XML document containing a DICOM dataset and convert it into a DICOM file
     *  @param doc xmlDocPtr containing XML document to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed XML content
     *  @param xfer output parameter indicating the transfer syntax to which the XML file was parsed
     *  @param metaInfo if true, metaheader attributes are read from the XML file, otherwise they are ignored
     *  @param checkNamespace if true, check XML namespace in document root
     *  @param validateDocument if true, validate the XML document after parsing
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readXmlDocument(xmlDocPtr doc,
        DcmFileFormat& fileformat,
        E_TransferSyntax& xfer,
        const bool metaInfo,
        const bool checkNamespace,
        const bool validateDocument,
        const bool stopOnError);

private:
    /** convert from UTF-8 to the current DICOM character set
     *  @param fromString input string
     *  @param toString output string
     *  @return EC_Normal upon success, an error code otherwise
     */
    bool convertUtf8ToCharset(const xmlChar* fromString, std::string& toString);

    /** check the type of the current XML node, report an error if there is a mismatch
     *  @param current pointer to current XML node
     *  @param name expected name of the current XML node
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition checkNode(xmlNodePtr current, const char* name);

    /** create a new, empty DICOM element corresponding to the given XML node pointer
     *  @param current pointer to current XML node
     *  @param newElem
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition createNewElement(xmlNodePtr current, DcmElement*& newElem);

    /** parse an attribute value and store it in the given DICOM element
     *  @param current pointer to current XML node
     *  @param element attribute value stored in this element
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition putElementContent(const xmlNodePtr current, DcmElement* element);

    /** parse a DICOM element that is not a sequence
     *  @param dataset
     *  @param current pointer to current XML node
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseElement(DcmItem* dataset, xmlNodePtr current);

    /** parse a DICOM sequence
     *  @param sequence
     *  @param current pointer to current XML node
     *  @param xfer transfer syntax in which the XML file is read
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseSequence(DcmSequenceOfItems* sequence, xmlNodePtr current, E_TransferSyntax xfer, const bool stopOnError);

    /** parse a DICOM pixel sequence of a compressed image files
     *  @param sequence
     *  @param current pointer to current XML node
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parsePixelSequence(DcmPixelSequence* sequence, xmlNodePtr current, const bool stopOnError);

    /** parse the metaheader part of an XML file containing a DICOM file.
     *  @param metainfo metaheader stored in this parameter
     *  @param current pointer to current XML node
     *  @param parse if true, parse the metaheader, otherwise just skip it
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseMetaHeader(DcmMetaInfo* metainfo, xmlNodePtr current, const bool parse, const bool stopOnError);

    /** parse the dataset part of an XML file containing a DICOM file or a DICOM dataset.
     *  @param dataset dataset stored in this parameter
     *  @param current pointer to current XML node
     *  @param xfer transfer syntax in which the XML file is read
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition parseDataSet(DcmItem* dataset, xmlNodePtr current, E_TransferSyntax xfer, const bool stopOnError);

    /** validate the given XML document and print error output if the validation fails
     *  @param doc pointer to XML document
     *  @return EC_Normal upon successful validation, an error code otherwise
     */
    OFCondition validateXmlDocument(xmlDocPtr doc);

    /// stores pointer to character encoding handler
    xmlCharEncodingHandlerPtr EncodingHandler;
};

}
}
#endif