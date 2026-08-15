/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: include/somi/representation/dcmdumpreader.h
 *
 *  @author: Eugene Nikulin
 *
 *  @brief: Helper class for converting a DcmDump to DICOM file or data set (adaptation of dcmtk/dump2dcm)
 *
 */

#ifndef NSSOMI_REPR_DCMDUMP_READER_H
#define NSSOMI_REPR_DCMDUMP_READER_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcspchrs.h>

class DcmFileFormat;

namespace somi
{
namespace repr
{

class DicomDumpReader
{
public:
    virtual ~DicomDumpReader() = default;

    /** read a DUMP file containing a DICOM dataset in the format produced by dcmdump
     *  @param ifname name of the DUMP file to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed JSON content
     *  @param xfer output parameter indicating the transfer syntax to which the JSON file was parsed
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readDumpFile(const char* ifname, DcmFileFormat& fileformat, E_TransferSyntax& xfer, bool stopOnError = false);

    /** read a DUMP stream containing a DICOM dataset in the format produced by dcmdump
     *  @param is stream containing DUMP data to be read
     *  @param fileformat DcmFileFormat instance to be populated with the parsed JSON content
     *  @param xfer output parameter indicating the transfer syntax to which the JSON file was parsed
     *  @param stopOnError if true, stop parsing and return an error code upon encountering a parse error,
     *    otherwise ignore parse errors and continue
     *  @return EC_Normal upon success, an error code otherwise
     */
    OFCondition readDumpStream(std::istream& is, DcmFileFormat& fileformat, E_TransferSyntax& xfer, bool stopOnError = false);
};

}
}
#endif
