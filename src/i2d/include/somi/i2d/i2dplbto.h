/*
 *
 *  Purpose: Class for conversion of image file into DICOM BTO Image IODs
 *
 */

#ifndef I2DPLBTO_H
#define I2DPLBTO_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/libi2d/i2doutpl.h>

class DCMTK_I2D_EXPORT I2DOutputPlugBTO : public I2DOutputPlug
{
public:
    /** Constructor, initializes member variables with standard values
     */
    I2DOutputPlugBTO();

    /** Virtual Destructor, clean up memory
     */
    ~I2DOutputPlugBTO() override;

    /** Virtual function that returns a short name of the plugin.
     *  @return The name of the plugin
     */
    std::string ident() override;

    /** Overwrites function from base class. Returns the Storage SOP class
     *  written by this plugin
     *  @param suppSOPs - [out] List of UIDs representing the supported SOP
     *                    classes supported by this plugin.
     *  @return none
     */
    void supportedSOPClassUIDs(std::list<std::string>& suppSOPs) override;

    /** Outputs SOP class specific information into dataset
     * @param dataset - [in/out] Dataset to write to
     * @return EC_Normal if successful, error otherwise
     */
    OFCondition convert(DcmDataset& dataset) const override;

    /** Do some completeness / validity checks. Should be called when
     *  dataset is completed and is about to be saved.
     *  @param dataset - [in] The dataset to check
     *  @return Error string if error occurs, empty string otherwise
     */
    std::string isValid(DcmDataset& dataset) const override;

    /** check if the output format supported by this plugin can write
     *  multi-frame images.
     *  @return true if multiframe is supported, false otherwise
     */
    bool supportsMultiframe() const override;

    /** Add multiframe specific attributes
     *  @param datset pointer to DICOM dataset, must not be NULL
     *  @param numberOfFrames number of frames in this dataset
     *  @return EC_Normal if successful, an error code otherwise
     */
    OFCondition insertMultiFrameAttributes(DcmDataset* targetDataset, size_t numberOfFrames) const override;

    OFBool colorModelPermitted(const OFString& photometricInterpretation, E_TransferSyntax outputTS) const override;

    OFCondition updateColorModel(OFString& photometricInterpretation, E_TransferSyntax outputTS) const override;

protected:
    /** Inserts attributes Rescale Slope/Intercept/Type, which have to be
     *  written (1C) if color model is MONOCHROME2 and BitsStored > 1.
     *  @param targetDataset - [out] The dataset to write to
     *  @return EC_Normal if insertion was successfull, error code otherwise
     */
    virtual OFCondition insertMonochromeAttribs(DcmDataset* targetDataset) const;

    /** Checks whether Image Pixel module attributes conform to the
     *  specification of a a 1 bit BTO object.
     *  @param dataset - [in] The dataset to check
     *  @return EC_Normal, if everything is fine, error code otherwise
     */
    virtual OFCondition handle1BitImage(DcmDataset* dataset) const;

    /** Checks whether Image Pixel module attributes conform to the
     *  specification of a a 8 bit BTO object.
     *  @param dataset - [in] The dataset to check
     *  @return EC_Normal, if everything is fine, error code otherwise
     */
    virtual OFCondition handle8BitImage(DcmDataset* dataset) const;

    /** Checks whether Image Pixel module attributes conform to the
     *  specification of a a 16 bit BTO object.
     *  @param dataset - [in] The dataset to check
     *  @return EC_Normal, if everything is fine, error code otherwise
     */
    virtual OFCondition handle16BitImage(DcmDataset* dataset) const;
};

#endif  // I2DPLBTO_H