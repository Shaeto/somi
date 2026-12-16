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

/*
 *
 *  Purpose: Implements conversion from image into DICOM BTO IODs
 *
 */

#include <somi/i2d/i2dplbto.h>
#include <dcmtk/dcmdata/dcdeftag.h> /* for DCM_ defines */
#include <dcmtk/dcmdata/dcuid.h>    /* for UID_ defines */
#include <dcmtk/dcmdata/libi2d/i2doutpl.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <somi/i2d/hlsx.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/ofstring.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>
#include <list>
#include <string>

I2DOutputPlugBTO::I2DOutputPlugBTO()
{
    DCMDATA_LIBI2D_DEBUG("I2DOutputPlugBTO: Output plugin for new Multiframe BTO SOPs initialized");
}


I2DOutputPlugBTO::~I2DOutputPlugBTO()
{
}


std::string I2DOutputPlugBTO::ident()
{
    return "New BTO Image SOP Classes";
}


void I2DOutputPlugBTO::supportedSOPClassUIDs(std::list<std::string>& suppSOPs)
{
    suppSOPs.push_back(UID_BreastTomosynthesisImageStorage);
}


OFCondition I2DOutputPlugBTO::convert(DcmDataset& dataset) const
{
    DCMDATA_LIBI2D_DEBUG("I2DOutputPlugBTO: Inserting new Multiframe BTO specific attributes");

    // Find out which of the new BTO SOP Class UIDs to use
    std::string photInt;
    Uint16 bitsAllocated;
    OFCondition cond = dataset.findAndGetUint16(DCM_BitsAllocated, bitsAllocated);
    if (cond.bad())
        return makeOFCondition(OFM_dcmdata,
            18,
            OF_error,
            "I2DOutputPlugBTO: Unable to determine correct SOP class due to missing Image Pixel module information");

    dataset.findAndGetOFStringArray(DCM_PhotometricInterpretation, photInt);

    if (bitsAllocated <= 1)
        cond = handle1BitImage(&dataset);
    else if (bitsAllocated <= 8)
        cond = handle8BitImage(&dataset);
    else if (bitsAllocated <= 16)
        cond = handle16BitImage(&dataset);
    else
        cond = makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Bits Allocated needs a value of [1..16] for conversion");

    // Remove Hologic imaging data private groups
    dataset.remove(DCM_HOLOGIC_SCO_FullImageResolution);
    dataset.remove(DCM_HOLOGIC_SCO_LowerImageResolution);
    dataset.remove(DCM_HOLOGIC_SCO_SoftwareVersion);
    dataset.remove(DCM_HOLOGIC_SCO_ImagingDataType);

    return cond;
}


std::string I2DOutputPlugBTO::isValid(DcmDataset& dataset) const
{
    std::string err;
    // Just return if checking was disabled
    if (!m_doAttribChecking)
        return err;

    DCMDATA_LIBI2D_DEBUG("I2DOutputPlugBTO: Checking new Multiframe BTO specific attributes");
    // WSD="Workstation", found in most BTO files
    err += checkAndInventType1Attrib(DCM_ConversionType, &dataset, "WSD");
    // As a default we do not expect the image to have burnt in annotations
    err += checkAndInventType1Attrib(DCM_BurnedInAnnotation, &dataset, "NO");

    return err;
}


OFCondition I2DOutputPlugBTO::handle1BitImage(DcmDataset* dataset) const
{
    if (!dataset)
        return EC_IllegalParameter;

    OFCondition cond;
    Uint16 u16 = 0;
    std::string str;
    cond = dataset->findAndGetOFStringArray(DCM_PhotometricInterpretation, str);
    if (cond.bad() || (str != "MONOCHROME2"))
        return makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Photometric Interpretation does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_SamplesPerPixel, u16);
    if (cond.bad() || (u16 != 1))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Samples Per Pixel does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_BitsStored, u16);
    if (cond.bad() || (u16 != 1))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Bits Stored does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_HighBit, u16);
    if (cond.bad() || (u16 != 0))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: High Bit does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_PixelRepresentation, u16);
    if (cond.bad() || (u16 != 0))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Pixel Representation does not fit SOP class");

    cond = dataset->putAndInsertOFStringArray(DCM_SOPClassUID, UID_MultiframeSingleBitSecondaryCaptureImageStorage);
    return cond;
}


OFCondition I2DOutputPlugBTO::handle8BitImage(DcmDataset* dataset) const
{
    if (!dataset)
        return EC_IllegalParameter;

    OFCondition cond;
    Uint16 u16 = 0;
    std::string str;
    cond = dataset->findAndGetOFStringArray(DCM_PhotometricInterpretation, str);
    if (cond.bad())
        return makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Photometric Interpretation not set for Pixel Data");
    if (str == "MONOCHROME2")  // Mult-Frame Grayscale Byte BTO Image
    {
        cond = dataset->findAndGetUint16(DCM_SamplesPerPixel, u16);
        if (cond.bad() || (u16 != 1))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Samples Per Pixel does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_BitsStored, u16);
        if (cond.bad() || (u16 != 8))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Bits Stored does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_HighBit, u16);
        if (cond.bad() || (u16 != 7))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: High Bit does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_PixelRepresentation, u16);
        if (cond.bad() || (u16 != 0))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Pixel Representation does not fit SOP class");

        // For MONOCHROME2 and Bits Stored > 1, rescale slope/intercept/type have to be inserted
        cond = insertMonochromeAttribs(dataset);

        // Insert SOP Class UID
        if (cond.good())
            cond = dataset->putAndInsertOFStringArray(DCM_SOPClassUID, UID_MultiframeGrayscaleByteSecondaryCaptureImageStorage);
    }
    else if ((str == "YBR_FULL_422") || (str == "RGB"))  // Mult-Frame True Color Byte BTO Image
    {
        cond = dataset->findAndGetUint16(DCM_SamplesPerPixel, u16);
        if (cond.bad() || (u16 != 3))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Samples Per Pixel does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_BitsStored, u16);
        if (cond.bad() || (u16 != 8))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Bits Stored does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_HighBit, u16);
        if (cond.bad() || (u16 != 7))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: High Bit does not fit SOP class");

        cond = dataset->findAndGetUint16(DCM_PixelRepresentation, u16);
        if (cond.bad() || (u16 != 0))
            return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Pixel Representation does not fit SOP class");

        if (str == "RGB")  // For RGB, Planar Configuration must be present and set to 0
        {
            cond = dataset->findAndGetUint16(DCM_PlanarConfiguration, u16);
            if (cond.bad() || (u16 != 0))
                return makeOFCondition(
                    OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Planar Configuration does not fit SOP class");
        }
        // Insert SOP Class UID
        if (cond.good())
            cond = dataset->putAndInsertOFStringArray(DCM_SOPClassUID, UID_MultiframeTrueColorSecondaryCaptureImageStorage);
    }
    else
        return makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Photometric Interpretation does not fit SOP class");

    return cond;
}


OFCondition I2DOutputPlugBTO::handle16BitImage(DcmDataset* dataset) const
{
    if (!dataset)
        return EC_IllegalParameter;

    OFCondition cond;
    Uint16 u16 = 0;
    std::string str;
    cond = dataset->findAndGetOFStringArray(DCM_PhotometricInterpretation, str);
    if (cond.bad() || (str != "MONOCHROME2"))
        return makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Photometric Interpretation does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_SamplesPerPixel, u16);
    if (cond.bad() || (u16 != 1))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Samples Per Pixel does not fit SOP class");

    Uint16 bitsStored;
    cond = dataset->findAndGetUint16(DCM_BitsStored, bitsStored);
    if (cond.bad() || (bitsStored >= 16) || (bitsStored < 9))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Bits Stored does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_HighBit, u16);
    if (cond.bad() || (u16 != bitsStored - 1))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: High Bit does not fit SOP class");

    cond = dataset->findAndGetUint16(DCM_PixelRepresentation, u16);
    if (cond.bad() || (u16 != 0))
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Pixel Representation does not fit SOP class");

    // Insert SOP Class UID
    cond = dataset->findAndGetOFStringArray(DCM_SOPClassUID, str);
    if (cond.bad() || str.empty())
        cond = dataset->putAndInsertOFStringArray(DCM_SOPClassUID, UID_BreastTomosynthesisImageStorage);

    // For MONOCHROME2 and Bits Stored > 1, rescale slope/intercept/type have to be inserted
    if (cond.good())
        cond = insertMonochromeAttribs(dataset);

    return cond;
}


OFCondition I2DOutputPlugBTO::insertMonochromeAttribs(DcmDataset* targetDataset) const
{
    OFCondition cond;
    // Rescale Intercept, set to 0 (constant enumerated value)
    cond = targetDataset->putAndInsertOFStringArray(DCM_RescaleIntercept, "0");
    // Rescale Slope, set to 1 (constant enumerated value)
    if (cond.good())
        cond = targetDataset->putAndInsertOFStringArray(DCM_RescaleSlope, "1");
    // Rescale type, set to unspecified "US" (constant enumerated value)
    if (cond.good())
        cond = targetDataset->putAndInsertOFStringArray(DCM_RescaleType, "US");
    // Rescale type, set to unspecified "IDENTITY" (constant enumerated value)
    if (cond.good())
        cond = targetDataset->putAndInsertOFStringArray(DCM_PresentationLUTShape, "IDENTITY");
    else
        return makeOFCondition(
            OFM_dcmdata, 18, OF_error, "I2DOutputPlugBTO: Unable to insert attributes for Rescale Slope/Intercept/Type");
    return EC_Normal;
}


bool I2DOutputPlugBTO::supportsMultiframe() const
{
    return true;
}

OFBool I2DOutputPlugBTO::colorModelPermitted(
    [[maybe_unused]] const OFString& photometricInterpretation, [[maybe_unused]] E_TransferSyntax outputTS) const
{
    // no restrictions for now
    return OFTrue;
}

OFCondition I2DOutputPlugBTO::updateColorModel(
    [[maybe_unused]] OFString& photometricInterpretation, [[maybe_unused]] E_TransferSyntax outputTS) const
{
    return EC_Normal;
}

OFCondition I2DOutputPlugBTO::insertMultiFrameAttributes(DcmDataset* targetDataset, size_t numberOfFrames) const
{
    if ((!targetDataset) || (numberOfFrames == 0))
        return EC_IllegalParameter;

    // Note: Instead of FrameTime and FrameTimeVector, Multiframe BTO
    // also supports (0018,2001) PageNumberVector as an attribute to which the FrameIncrementPointer
    // may point. This might be useful for single-bit images, which are most likely scanned documents.
    // Currently we always generate a FrameTime.

    char numFrames[30];
    OFStandard::snprintf(numFrames, 30, "%lu", numberOfFrames);
    OFCondition cond = targetDataset->putAndInsertOFStringArray(DCM_NumberOfFrames, numFrames);

    // BTO permits FrameTime and FrameIncrementPointer only when multiple frames are present.
    if (numberOfFrames > 1)
    {
        char frameTime[30];
        size_t fTime = DCMTK_I2D_Default_Frame_Time;
        OFStandard::snprintf(frameTime, 30, "%lu", fTime);
        if (cond.good())
            cond = targetDataset->putAndInsertOFStringArray(DCM_FrameTime, frameTime);
        if (cond.good())
            cond = targetDataset->putAndInsertTagKey(DCM_FrameIncrementPointer, DCM_FrameTime);
    }
    return cond;
}
