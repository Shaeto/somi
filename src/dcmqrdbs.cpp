/*
 *
 *  Copyright (C) 1993-2005, OFFIS
 *
 *  This software and supporting documentation were developed by
 *
 *    Kuratorium OFFIS e.V.
 *    Healthcare Information and Communication Systems
 *    Escherweg 2
 *    D-26121 Oldenburg, Germany
 *
 *  THIS SOFTWARE IS MADE AVAILABLE,  AS IS,  AND OFFIS MAKES NO  WARRANTY
 *  REGARDING  THE  SOFTWARE,  ITS  PERFORMANCE,  ITS  MERCHANTABILITY  OR
 *  FITNESS FOR ANY PARTICULAR USE, FREEDOM FROM ANY COMPUTER DISEASES  OR
 *  ITS CONFORMITY TO ANY SPECIFICATION. THE ENTIRE RISK AS TO QUALITY AND
 *  PERFORMANCE OF THE SOFTWARE IS WITH THE USER.
 *
 *  Module:  dcmqrdb
 *
 *  Author:  Marco Eichelberg
 *
 *  Purpose: class DcmQueryRetrieveDatabaseStatus
 *
 *  Last Update:      $Author$
 *  Update Date:      $Date$
 *  Source File:      $Source$
 *  CVS/RCS Revision: $Revision$
 *  Status:           $State$
 *
 *  CVS/RCS Log at end of file
 *
 */

#include <somi/dcmqrdbs.h>
#include <dcmtk/dcmdata/dcdatset.h>  /* for class DcmDataset */
#include <dcmtk/dcmdata/dcvrat.h>    // for DcmAttributTag
#include <dcmtk/dcmdata/dcvrlo.h>    // for DcmLongString
#include <dcmtk/dcmdata/dcdeftag.h>  // for DCM_OffendingElement, ...
#include <somi/logfactory.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>
#include <string>


DcmQueryRetrieveDatabaseStatus::DcmQueryRetrieveDatabaseStatus(Uint16 status) : status_(status), statusDetail_(NULL)
{
    m_image_params = NULL;
}

DcmQueryRetrieveDatabaseStatus::DcmQueryRetrieveDatabaseStatus(const DcmQueryRetrieveDatabaseStatus& org)
: status_(org.status_)
, statusDetail_(NULL)
, m_image_params(NULL)
{
    if (org.statusDetail_)
        statusDetail_ = OFstatic_cast(DcmDataset*, org.statusDetail_->clone());
}

DcmQueryRetrieveDatabaseStatus::~DcmQueryRetrieveDatabaseStatus()
{
    if (statusDetail_)
        delete statusDetail_;
}

DcmQueryRetrieveDatabaseStatus& DcmQueryRetrieveDatabaseStatus::operator=(const DcmQueryRetrieveDatabaseStatus& org)
{
    if (this != &org)
    {
        status_ = org.status_;
        if (org.statusDetail_ != statusDetail_)
        {
            if (statusDetail_)
                delete statusDetail_;
            if (org.statusDetail_)
                statusDetail_ = OFstatic_cast(DcmDataset*, org.statusDetail_->clone());
            else
                statusDetail_ = NULL;
        }
        m_image_params = nullptr;
    }
    return *this;
}

void DcmQueryRetrieveDatabaseStatus::addStatusDetail(const DcmElement& elem)
// Task         : This function adds information to the status detail information container.
// Parameters   :
//                elem         - [in] Element that shall be added to the status detail information
// Return Value : none.
{
    DcmAttributeTag* at;
    DcmLongString* lo;

    // Create the container object if necessary
    if (statusDetail_ == NULL)
        statusDetail_ = new DcmDataset();

    // Determine the element's data type
    DcmVR vr(elem.ident());

    // Depending on the element's identification, insert different
    // types of objects into the container.
    switch (elem.ident())
    {
        case EVR_LO:
            lo = new DcmLongString(static_cast<const DcmLongString&>(elem));
            if (lo->getLength() > vr.getMaxValueLength())
            {
                somiVLOG_WARN("AddStatusDetail: value too large (max %lu) for %s: (%04X,%04X)",
                    (unsigned long) (vr.getMaxValueLength()),
                    vr.getVRName(),
                    lo->getGTag(),
                    lo->getETag());
            }
            statusDetail_->insert(lo, true /*replaceOld*/);
            break;
        case EVR_AT:
            at = new DcmAttributeTag(static_cast<const DcmAttributeTag&>(elem));
            if (at->getLength() > vr.getMaxValueLength())
            {
                somiVLOG_WARN("AddStatusDetail: INTERNAL ERROR: value too large (max %lu) for %s: (%04X,%04X)",
                    (unsigned long) (vr.getMaxValueLength()),
                    vr.getVRName(),
                    at->getGTag(),
                    at->getETag());
            }
            statusDetail_->insert(at, true /*replaceOld*/);
            break;
        case EVR_AE:
            [[fallthrough]];
        case EVR_AS:
            [[fallthrough]];
        case EVR_CS:
            [[fallthrough]];
        case EVR_DA:
            [[fallthrough]];
        case EVR_DS:
            [[fallthrough]];
        case EVR_DT:
            [[fallthrough]];
        case EVR_FL:
            [[fallthrough]];
        case EVR_FD:
            [[fallthrough]];
        case EVR_IS:
            [[fallthrough]];
        case EVR_LT:
            [[fallthrough]];
        case EVR_OB:
            [[fallthrough]];
        case EVR_OD:
            [[fallthrough]];
        case EVR_OF:
            [[fallthrough]];
        case EVR_OL:
            [[fallthrough]];
        case EVR_OV:
            [[fallthrough]];
        case EVR_OW:
            [[fallthrough]];
        case EVR_PN:
            [[fallthrough]];
        case EVR_SH:
            [[fallthrough]];
        case EVR_SL:
            [[fallthrough]];
        case EVR_SQ:
            [[fallthrough]];
        case EVR_SS:
            [[fallthrough]];
        case EVR_ST:
            [[fallthrough]];
        case EVR_SV:
            [[fallthrough]];
        case EVR_TM:
            [[fallthrough]];
        case EVR_UC:
            [[fallthrough]];
        case EVR_UI:
            [[fallthrough]];
        case EVR_UL:
            [[fallthrough]];
        case EVR_UR:
            [[fallthrough]];
        case EVR_US:
            [[fallthrough]];
        case EVR_UT:
            [[fallthrough]];
        case EVR_UV:
            [[fallthrough]];
        case EVR_ox:
            [[fallthrough]];
        case EVR_px:
            [[fallthrough]];
        case EVR_xs:
            [[fallthrough]];
        case EVR_lt:
            [[fallthrough]];
        case EVR_na:
            [[fallthrough]];
        case EVR_up:
            [[fallthrough]];
        case EVR_item:
            [[fallthrough]];
        case EVR_metainfo:
            [[fallthrough]];
        case EVR_dataset:
            [[fallthrough]];
        case EVR_fileFormat:
            [[fallthrough]];
        case EVR_dicomDir:
            [[fallthrough]];
        case EVR_dirRecord:
            [[fallthrough]];
        case EVR_pixelSQ:
            [[fallthrough]];
        case EVR_pixelItem:
            [[fallthrough]];
        case EVR_UNKNOWN:
            [[fallthrough]];
        case EVR_UN:
            [[fallthrough]];
        case EVR_PixelData:
            [[fallthrough]];
        case EVR_OverlayData:
            [[fallthrough]];
        case EVR_UNKNOWN2B:
            [[fallthrough]];
        default:
            // other status detail is not supported
            somiVLOG_ERR("AddStatusDetail: unsupported status detail type: %s", vr.getVRName());
            break;
    }
}

void DcmQueryRetrieveDatabaseStatus::putOffendingElements(const DcmTagKey& tag)
// Task         : This function inserts the tag of an offending element into the
//                corresponding member variable, unless this tag is already con-
//                tained in this variable.
// Parameters   : tag - [in] The tag that shall be inserted.
// Return Value : none.
{
    DcmTagKey errortag;
    /// list of offending elements
    DcmAttributeTag* offendingElements = nullptr;
    DcmElement* _offendingElements = nullptr;

    // clone OffendingElement if it exists
    if (!statusDetail_ || statusDetail_->findAndGetElement(DCM_OffendingElement, _offendingElements, false, true).bad())
    {
        offendingElements = nullptr;
    }
    else
    {
        offendingElements = static_cast<DcmAttributeTag*>(_offendingElements);
    }

    // create new if not
    if (!offendingElements)
        offendingElements = new DcmAttributeTag(DCM_OffendingElement);

    // determine how many offending elements there have been so far
    unsigned long d = offendingElements->getVM();

    // if this is the first one, insert it at position 0
    if (d == 0)
    {
        offendingElements->putTagVal(tag, 0);
    }
    // if this is not the first one, insert it at the end
    // but only if it is not yet contained.
    else
    {
        bool tagFound = false;
        for (unsigned long j = 0; j < d && !tagFound; j++)
        {
            offendingElements->getTagVal(errortag, j);
            if (errortag == tag)
                tagFound = true;
        }

        if (!tagFound)
            offendingElements->putTagVal(tag, d);
    }

    addStatusDetail(*offendingElements);
    delete offendingElements;
}

// ----------------------------------------------------------------------------

void DcmQueryRetrieveDatabaseStatus::putErrorElements(const DcmTagKey& tag)
// Task         : This function inserts the tag of an error element into the
//                corresponding member variable, without checking if it is already
//                contained in this variable.
// Parameters   : tag - [in] The tag that shall be inserted.
// Return Value : none.
{
    DcmAttributeTag* errorElements = nullptr;
    DcmElement* _errorElements = nullptr;

    if (!statusDetail_ || statusDetail_->findAndGetElement(DCM_OffendingElement, _errorElements, false, true).bad())
    {
        errorElements = nullptr;
    }
    else
    {
        errorElements = static_cast<DcmAttributeTag*>(_errorElements);
    }

    if (!errorElements)
        errorElements = new DcmAttributeTag(DCM_OffendingElement);

    // insert tag
    errorElements->putTagVal(tag, errorElements->getVM());

    addStatusDetail(*errorElements);

    delete errorElements;
}

void DcmQueryRetrieveDatabaseStatus::putErrorComments(const std::string& errorMsg)
{
    /// error comment
    DcmLongString* errorComment = nullptr;
    DcmElement* _errorComment = nullptr;

    if (!statusDetail_ || statusDetail_->findAndGetElement(DCM_ErrorComment, _errorComment, false, true).bad())
    {
        errorComment = nullptr;
    }
    else
    {
        errorComment = static_cast<DcmLongString*>(_errorComment);
    }

    if (!errorComment)
        errorComment = new DcmLongString(DCM_ErrorComment, 0);

    errorComment->putString(errorMsg.c_str(), errorMsg.size());

    addStatusDetail(*errorComment);

    delete errorComment;
}

void DcmQueryRetrieveDatabaseStatus::deleteStatusDetail()
{
    if (statusDetail_)
        delete statusDetail_;
    statusDetail_ = NULL;
}

DcmDataset* DcmQueryRetrieveDatabaseStatus::getStatusDetail()
{
    return statusDetail_;
}

DcmDataset* DcmQueryRetrieveDatabaseStatus::extractStatusDetail()
{
    DcmDataset* result = statusDetail_;
    statusDetail_ = NULL;
    return result;
}
