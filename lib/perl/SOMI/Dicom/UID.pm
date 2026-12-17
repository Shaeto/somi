package SOMI::Dicom::UID;

use strict;
use warnings;

# Этот файл сгенерирован автоматически [17-12-2026 12:54:19] из /usr/include/dcmtk/dcmdata/dcuid.h


# DICOM Defined Standard Application Context UID
use constant UID_StandardApplicationContext => '1.2.840.10008.3.1.1.1';

#
## Defined Transfer Syntax UIDs
#

# Implicit VR Little Endian: Default Transfer Syntax for DICOM
use constant UID_LittleEndianImplicitTransferSyntax => '1.2.840.10008.1.2';
# Explicit VR Little Endian
use constant UID_LittleEndianExplicitTransferSyntax => '1.2.840.10008.1.2.1';
# Explicit VR Big Endian - RETIRED
use constant UID_BigEndianExplicitTransferSyntax => '1.2.840.10008.1.2.2';
# Encapsulated Uncompressed Explicit VR Little Endian
use constant UID_EncapsulatedUncompressedExplicitVRLittleEndianTransferSyntax => '1.2.840.10008.1.2.1.98';
# Deflated Explicit VR Little Endian
use constant UID_DeflatedExplicitVRLittleEndianTransferSyntax => '1.2.840.10008.1.2.1.99';
# Deflated Image Frame Compression
use constant UID_DeflatedImageFrameCompressionTransferSyntax => '1.2.840.10008.1.2.8.1';
## JPEG Baseline (Process 1): Default Transfer Syntax
#  for Lossy JPEG 8 Bit Image Compression
#
use constant UID_JPEGProcess1TransferSyntax => '1.2.840.10008.1.2.4.50';
## JPEG Extended (Process 2 & 4): Default Transfer Syntax
#  for Lossy JPEG 12 Bit Image Compression (Process 4 only)
#
use constant UID_JPEGProcess2_4TransferSyntax => '1.2.840.10008.1.2.4.51';
# JPEG Extended (Process 3 & 5) - RETIRED
use constant UID_JPEGProcess3_5TransferSyntax => '1.2.840.10008.1.2.4.52';
# JPEG Spectral Selection, Non-Hierarchical (Process 6 & 8) - RETIRED
use constant UID_JPEGProcess6_8TransferSyntax => '1.2.840.10008.1.2.4.53';
# JPEG Spectral Selection, Non-Hierarchical (Process 7 & 9) - RETIRED
use constant UID_JPEGProcess7_9TransferSyntax => '1.2.840.10008.1.2.4.54';
# JPEG Full Progression, Non-Hierarchical (Process 10 & 12) - RETIRED
use constant UID_JPEGProcess10_12TransferSyntax => '1.2.840.10008.1.2.4.55';
# JPEG Full Progression, Non-Hierarchical (Process 11 & 13) - RETIRED
use constant UID_JPEGProcess11_13TransferSyntax => '1.2.840.10008.1.2.4.56';
# JPEG Lossless, Non-Hierarchical (Process 14)
use constant UID_JPEGProcess14TransferSyntax => '1.2.840.10008.1.2.4.57';
# JPEG Lossless, Non-Hierarchical (Process 15) - RETIRED
use constant UID_JPEGProcess15TransferSyntax => '1.2.840.10008.1.2.4.58';
# JPEG Extended, Hierarchical (Process 16 & 18) - RETIRED
use constant UID_JPEGProcess16_18TransferSyntax => '1.2.840.10008.1.2.4.59';
# JPEG Extended, Hierarchical (Process 17 & 19) - RETIRED
use constant UID_JPEGProcess17_19TransferSyntax => '1.2.840.10008.1.2.4.60';
# JPEG Spectral Selection, Hierarchical (Process 20 & 22) - RETIRED
use constant UID_JPEGProcess20_22TransferSyntax => '1.2.840.10008.1.2.4.61';
# JPEG Spectral Selection, Hierarchical (Process 21 & 23) - RETIRED
use constant UID_JPEGProcess21_23TransferSyntax => '1.2.840.10008.1.2.4.62';
# JPEG Full Progression, Hierarchical (Process 24 & 26) - RETIRED
use constant UID_JPEGProcess24_26TransferSyntax => '1.2.840.10008.1.2.4.63';
# JPEG Full Progression, Hierarchical (Process 25 & 27) - RETIRED
use constant UID_JPEGProcess25_27TransferSyntax => '1.2.840.10008.1.2.4.64';
# JPEG Lossless, Hierarchical (Process 28) - RETIRED
use constant UID_JPEGProcess28TransferSyntax => '1.2.840.10008.1.2.4.65';
# JPEG Lossless, Hierarchical (Process 29) - RETIRED
use constant UID_JPEGProcess29TransferSyntax => '1.2.840.10008.1.2.4.66';
## JPEG Lossless, Non-Hierarchical, First-Order Prediction (Process 14
#  [Selection Value 1]): Default Transfer Syntax for Lossless JPEG Image Compression
#
use constant UID_JPEGProcess14SV1TransferSyntax => '1.2.840.10008.1.2.4.70';
# JPEG-LS Lossless Image Compression
use constant UID_JPEGLSLosslessTransferSyntax => '1.2.840.10008.1.2.4.80';
# JPEG-LS Lossy (Near-Lossless) Image Compression
use constant UID_JPEGLSLossyTransferSyntax => '1.2.840.10008.1.2.4.81';
# JPEG 2000 Image Compression (Lossless Only)
use constant UID_JPEG2000LosslessOnlyTransferSyntax => '1.2.840.10008.1.2.4.90';
# JPEG 2000 Image Compression (Lossless or Lossy)
use constant UID_JPEG2000TransferSyntax => '1.2.840.10008.1.2.4.91';
# JPEG 2000 Part 2 Multi-component Image Compression (Lossless Only)
use constant UID_JPEG2000Part2MulticomponentImageCompressionLosslessOnlyTransferSyntax => '1.2.840.10008.1.2.4.92';
# JPEG 2000 Part 2 Multi-component Image Compression (Lossless or Lossy)
use constant UID_JPEG2000Part2MulticomponentImageCompressionTransferSyntax => '1.2.840.10008.1.2.4.93';
# JPIP Referenced
use constant UID_JPIPReferencedTransferSyntax => '1.2.840.10008.1.2.4.94';
# JPIP Referenced Deflate
use constant UID_JPIPReferencedDeflateTransferSyntax => '1.2.840.10008.1.2.4.95';
# MPEG2 Main Profile @ Main Level (changed with DICOM 2016e to: MPEG2 Main Profile / Main Level)
use constant UID_MPEG2MainProfileAtMainLevelTransferSyntax => '1.2.840.10008.1.2.4.100';
# Fragmentable MPEG2 Main Profile / Main Level
use constant UID_FragmentableMPEG2MainProfileMainLevelTransferSyntax => '1.2.840.10008.1.2.4.100.1';
# MPEG2 Main Profile @ High Level (changed with DICOM 2016e to: MPEG2 Main Profile / High Level)
use constant UID_MPEG2MainProfileAtHighLevelTransferSyntax => '1.2.840.10008.1.2.4.101';
# Fragmentable MPEG-4 AVC/H.264 High Profile / Level 4.1
use constant UID_FragmentableMPEG2MainProfileHighLevelTransferSyntax => '1.2.840.10008.1.2.4.101.1';
# MPEG-4 AVC/H.264 High Profile / Level 4.1
use constant UID_MPEG4HighProfileLevel4_1TransferSyntax => '1.2.840.10008.1.2.4.102';
# Fragmentable MPEG-4 AVC/H.264 High Profile / Level 4.1
use constant UID_FragmentableMPEG4HighProfileLevel4_1TransferSyntax => '1.2.840.10008.1.2.4.102.1';
# MPEG-4 AVC/H.264 BD-compatible High Profile / Level 4.1
use constant UID_MPEG4BDcompatibleHighProfileLevel4_1TransferSyntax => '1.2.840.10008.1.2.4.103';
# Fragmentable MPEG-4 AVC/H.264 BD-compatible High Profile / Level 4.1
use constant UID_FragmentableMPEG4BDcompatibleHighProfileLevel4_1TransferSyntax => '1.2.840.10008.1.2.4.103.1';
# MPEG-4 AVC/H.264 High Profile / Level 4.2 For 2D Video
use constant UID_MPEG4HighProfileLevel4_2_For2DVideoTransferSyntax => '1.2.840.10008.1.2.4.104';
# Fragmentable MPEG-4 AVC/H.264 High Profile / Level 4.2 For 2D Video
use constant UID_FragmentableMPEG4HighProfileLevel4_2_For2DVideoTransferSyntax => '1.2.840.10008.1.2.4.104.1';
# MPEG-4 AVC/H.264 High Profile / Level 4.2 For 3D Video
use constant UID_MPEG4HighProfileLevel4_2_For3DVideoTransferSyntax => '1.2.840.10008.1.2.4.105';
# Fragmentable MPEG-4 AVC/H.264 High Profile / Level 4.2 For 3D Video
use constant UID_FragmentableMPEG4HighProfileLevel4_2_For3DVideoTransferSyntax => '1.2.840.10008.1.2.4.105.1';
# MPEG-4 AVC/H.264 Stereo High Profile / Level 4.2
use constant UID_MPEG4StereoHighProfileLevel4_2TransferSyntax => '1.2.840.10008.1.2.4.106';
# Fragmentable MPEG-4 AVC/H.264 Stereo High Profile / Level 4.2
use constant UID_FragmentableMPEG4StereoHighProfileLevel4_2TransferSyntax => '1.2.840.10008.1.2.4.106.1';
# HEVC/H.265 Main Profile / Level 5.1
use constant UID_HEVCMainProfileLevel5_1TransferSyntax => '1.2.840.10008.1.2.4.107';
# HEVC/H.265 Main 10 Profile / Level 5.1
use constant UID_HEVCMain10ProfileLevel5_1TransferSyntax => '1.2.840.10008.1.2.4.108';
# JPEG XL Lossless
use constant UID_JPEGXLLosslessTransferSyntax => '1.2.840.10008.1.2.4.110';
# JPEG XL JPEG Recompression
use constant UID_JPEGXLJPEGRecompressionTransferSyntax => '1.2.840.10008.1.2.4.111';
# JPEG XL
use constant UID_JPEGXLTransferSyntax => '1.2.840.10008.1.2.4.112';
# High-Throughput JPEG 2000 Image Compression (Lossless Only)
use constant UID_HighThroughputJPEG2000ImageCompressionLosslessOnlyTransferSyntax => '1.2.840.10008.1.2.4.201';
# High-Throughput JPEG 2000 with RPCL Options Image Compression (Lossless Only)
use constant UID_HighThroughputJPEG2000RPCLImageCompressionLosslessOnlyTransferSyntax => '1.2.840.10008.1.2.4.202';
# High-Throughput JPEG 2000 Image Compression
use constant UID_HighThroughputJPEG2000ImageCompressionTransferSyntax => '1.2.840.10008.1.2.4.203';
# JPIP HTJ2K Referenced
use constant UID_JPIPHTJ2KReferencedTransferSyntax => '1.2.840.10008.1.2.4.204';
# JPIP HTJ2K Referenced Deflate
use constant UID_JPIPHTJ2KReferencedDeflateTransferSyntax => '1.2.840.10008.1.2.4.205';
# RLE Lossless
use constant UID_RLELosslessTransferSyntax => '1.2.840.10008.1.2.5';
# SMPTE ST 2110-20 Uncompressed Progressive Active Video
use constant UID_SMPTEST2110_20_UncompressedProgressiveActiveVideoTransferSyntax => '1.2.840.10008.1.2.7.1';
# SMPTE ST 2110-20 Uncompressed Interlaced Active Video
use constant UID_SMPTEST2110_20_UncompressedInterlacedActiveVideoTransferSyntax => '1.2.840.10008.1.2.7.2';
# SMPTE ST 2110-30 PCM Digital Audio
use constant UID_SMPTEST2110_30_PCMDigitalAudioTransferSyntax => '1.2.840.10008.1.2.7.3';

## RFC 2557 MIME Encapsulation (RETIRED) was only a pseudo transfer syntax used
#  to refer to MIME encapsulated HL7 CDA documents from a DICOMDIR when stored
#  on a DICOM storage medium. It was never used for network communication
#  or encoding of DICOM objects.
#
use constant UID_RETIRED_RFC2557MIMEEncapsulationTransferSyntax => '1.2.840.10008.1.2.6.1';

## XML Encoding (RETIRED) was only a pseudo transfer syntax used to refer to
#  encapsulated HL7 CDA documents from a DICOMDIR when stored on a DICOM storage
#  medium. It was never used for network communication or encoding of DICOM objects.
#
use constant UID_RETIRED_XMLEncodingTransferSyntax => '1.2.840.10008.1.2.6.2';

## Private transfer syntax defined by GE. This transfer syntax is identical to
#  Implicit VR Little Endian, except that Pixel Data are encoded in big endian.
#
use constant UID_PrivateGE_LEI_WithBigEndianPixelDataTransferSyntax => '1.2.840.113619.5.2';

#
## Defined SOP Class UIDs according to DICOM standard
#

# Storage (DICOM)
use constant UID_RETIRED_StoredPrintStorage => '1.2.840.10008.5.1.1.27';
use constant UID_RETIRED_HardcopyGrayscaleImageStorage => '1.2.840.10008.5.1.1.29';
use constant UID_RETIRED_HardcopyColorImageStorage => '1.2.840.10008.5.1.1.30';
use constant UID_ComputedRadiographyImageStorage => '1.2.840.10008.5.1.4.1.1.1';
use constant UID_DigitalXRayImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.1.1';
use constant UID_DigitalXRayImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.1.1.1';
use constant UID_DigitalMammographyXRayImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.1.2';
use constant UID_DigitalMammographyXRayImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.1.2.1';
use constant UID_DigitalIntraOralXRayImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.1.3';
use constant UID_DigitalIntraOralXRayImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.1.3.1';
use constant UID_CTImageStorage => '1.2.840.10008.5.1.4.1.1.2';
use constant UID_EnhancedCTImageStorage => '1.2.840.10008.5.1.4.1.1.2.1';
use constant UID_LegacyConvertedEnhancedCTImageStorage => '1.2.840.10008.5.1.4.1.1.2.2';
use constant UID_CTImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.2.3';
use constant UID_EnhancedCTImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.2.4';
use constant UID_LegacyConvertedEnhancedCTImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.2.5';
use constant UID_RETIRED_UltrasoundMultiframeImageStorage => '1.2.840.10008.5.1.4.1.1.3';
use constant UID_UltrasoundMultiframeImageStorage => '1.2.840.10008.5.1.4.1.1.3.1';
use constant UID_MRImageStorage => '1.2.840.10008.5.1.4.1.1.4';
use constant UID_EnhancedMRImageStorage => '1.2.840.10008.5.1.4.1.1.4.1';
use constant UID_MRSpectroscopyStorage => '1.2.840.10008.5.1.4.1.1.4.2';
use constant UID_EnhancedMRColorImageStorage => '1.2.840.10008.5.1.4.1.1.4.3';
use constant UID_LegacyConvertedEnhancedMRImageStorage => '1.2.840.10008.5.1.4.1.1.4.4';
use constant UID_RETIRED_NuclearMedicineImageStorage => '1.2.840.10008.5.1.4.1.1.5';
use constant UID_RETIRED_UltrasoundImageStorage => '1.2.840.10008.5.1.4.1.1.6';
use constant UID_UltrasoundImageStorage => '1.2.840.10008.5.1.4.1.1.6.1';
use constant UID_EnhancedUSVolumeStorage => '1.2.840.10008.5.1.4.1.1.6.2';
use constant UID_PhotoacousticImageStorage => '1.2.840.10008.5.1.4.1.1.6.3';
use constant UID_SecondaryCaptureImageStorage => '1.2.840.10008.5.1.4.1.1.7';
use constant UID_MultiframeSingleBitSecondaryCaptureImageStorage => '1.2.840.10008.5.1.4.1.1.7.1';
use constant UID_MultiframeGrayscaleByteSecondaryCaptureImageStorage => '1.2.840.10008.5.1.4.1.1.7.2';
use constant UID_MultiframeGrayscaleWordSecondaryCaptureImageStorage => '1.2.840.10008.5.1.4.1.1.7.3';
use constant UID_MultiframeTrueColorSecondaryCaptureImageStorage => '1.2.840.10008.5.1.4.1.1.7.4';
use constant UID_RETIRED_StandaloneOverlayStorage => '1.2.840.10008.5.1.4.1.1.8';
use constant UID_RETIRED_StandaloneCurveStorage => '1.2.840.10008.5.1.4.1.1.9';
use constant UID_TwelveLeadECGWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.1.1';
use constant UID_GeneralECGWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.1.2';
use constant UID_AmbulatoryECGWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.1.3';
use constant UID_General32BitECGWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.1.4';
use constant UID_HemodynamicWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.2.1';
use constant UID_CardiacElectrophysiologyWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.3.1';
use constant UID_BasicVoiceAudioWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.4.1';
use constant UID_GeneralAudioWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.4.2';
use constant UID_ArterialPulseWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.5.1';
use constant UID_RespiratoryWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.6.1';
use constant UID_MultichannelRespiratoryWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.6.2';
use constant UID_RoutineScalpElectroencephalogramWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.7.1';
use constant UID_ElectromyogramWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.7.2';
use constant UID_ElectrooculogramWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.7.3';
use constant UID_SleepElectroencephalogramWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.7.4';
use constant UID_BodyPositionWaveformStorage => '1.2.840.10008.5.1.4.1.1.9.8.1';
use constant UID_WaveformPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.9.100.1';
use constant UID_WaveformAcquisitionPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.9.100.2';
use constant UID_RETIRED_StandaloneModalityLUTStorage => '1.2.840.10008.5.1.4.1.1.10';
use constant UID_RETIRED_StandaloneVOILUTStorage => '1.2.840.10008.5.1.4.1.1.11';
use constant UID_GrayscaleSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.1';
use constant UID_ColorSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.2';
use constant UID_PseudoColorSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.3';
use constant UID_BlendingSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.4';
use constant UID_XAXRFGrayscaleSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.5';
use constant UID_GrayscalePlanarMPRVolumetricPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.6';
use constant UID_CompositingPlanarMPRVolumetricPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.7';
use constant UID_AdvancedBlendingPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.8';
use constant UID_VolumeRenderingVolumetricPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.9';
use constant UID_SegmentedVolumeRenderingVolumetricPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.10';
use constant UID_MultipleVolumeRenderingVolumetricPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.11';
use constant UID_VariableModalityLUTSoftcopyPresentationStateStorage => '1.2.840.10008.5.1.4.1.1.11.12';
use constant UID_XRayAngiographicImageStorage => '1.2.840.10008.5.1.4.1.1.12.1';
use constant UID_EnhancedXAImageStorage => '1.2.840.10008.5.1.4.1.1.12.1.1';
use constant UID_XRayRadiofluoroscopicImageStorage => '1.2.840.10008.5.1.4.1.1.12.2';
use constant UID_EnhancedXRFImageStorage => '1.2.840.10008.5.1.4.1.1.12.2.1';
use constant UID_RETIRED_XRayAngiographicBiPlaneImageStorage => '1.2.840.10008.5.1.4.1.1.12.3';
use constant UID_XRay3DAngiographicImageStorage => '1.2.840.10008.5.1.4.1.1.13.1.1';
use constant UID_XRay3DCraniofacialImageStorage => '1.2.840.10008.5.1.4.1.1.13.1.2';
use constant UID_BreastTomosynthesisImageStorage => '1.2.840.10008.5.1.4.1.1.13.1.3';
use constant UID_BreastProjectionXRayImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.13.1.4';
use constant UID_BreastProjectionXRayImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.13.1.5';
use constant UID_IntravascularOpticalCoherenceTomographyImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.14.1';
use constant UID_IntravascularOpticalCoherenceTomographyImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.14.2';
use constant UID_NuclearMedicineImageStorage => '1.2.840.10008.5.1.4.1.1.20';
use constant UID_ParametricMapStorage => '1.2.840.10008.5.1.4.1.1.30';
use constant UID_RawDataStorage => '1.2.840.10008.5.1.4.1.1.66';
use constant UID_SpatialRegistrationStorage => '1.2.840.10008.5.1.4.1.1.66.1';
use constant UID_SpatialFiducialsStorage => '1.2.840.10008.5.1.4.1.1.66.2';
use constant UID_DeformableSpatialRegistrationStorage => '1.2.840.10008.5.1.4.1.1.66.3';
use constant UID_SegmentationStorage => '1.2.840.10008.5.1.4.1.1.66.4';
use constant UID_SurfaceSegmentationStorage => '1.2.840.10008.5.1.4.1.1.66.5';
use constant UID_TractographyResultsStorage => '1.2.840.10008.5.1.4.1.1.66.6';
use constant UID_LabelMapSegmentationStorage => '1.2.840.10008.5.1.4.1.1.66.7';
use constant UID_HeightMapSegmentationStorage => '1.2.840.10008.5.1.4.1.1.66.8';
use constant UID_RealWorldValueMappingStorage => '1.2.840.10008.5.1.4.1.1.67';
use constant UID_SurfaceScanMeshStorage => '1.2.840.10008.5.1.4.1.1.68.1';
use constant UID_SurfaceScanPointCloudStorage => '1.2.840.10008.5.1.4.1.1.68.2';
use constant UID_RETIRED_VLImageStorage => '1.2.840.10008.5.1.4.1.1.77.1';
use constant UID_VLEndoscopicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.1';
use constant UID_VideoEndoscopicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.1.1';
use constant UID_VLMicroscopicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.2';
use constant UID_VideoMicroscopicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.2.1';
use constant UID_VLSlideCoordinatesMicroscopicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.3';
use constant UID_VLPhotographicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.4';
use constant UID_VideoPhotographicImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.4.1';
use constant UID_OphthalmicPhotography8BitImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.1';
use constant UID_OphthalmicPhotography16BitImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.2';
use constant UID_StereometricRelationshipStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.3';
use constant UID_OphthalmicTomographyImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.4';
use constant UID_WideFieldOphthalmicPhotographyStereographicProjectionImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.5';
use constant UID_WideFieldOphthalmicPhotography3DCoordinatesImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.6';
use constant UID_OphthalmicOpticalCoherenceTomographyEnFaceImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.7';
use constant UID_OphthalmicOpticalCoherenceTomographyBscanVolumeAnalysisStorage => '1.2.840.10008.5.1.4.1.1.77.1.5.8';
use constant UID_VLWholeSlideMicroscopyImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.6';
use constant UID_DermoscopicPhotographyImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.7';
use constant UID_ConfocalMicroscopyImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.8';
use constant UID_ConfocalMicroscopyTiledPyramidalImageStorage => '1.2.840.10008.5.1.4.1.1.77.1.9';
use constant UID_RETIRED_VLMultiframeImageStorage => '1.2.840.10008.5.1.4.1.1.77.2';
use constant UID_LensometryMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.1';
use constant UID_AutorefractionMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.2';
use constant UID_KeratometryMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.3';
use constant UID_SubjectiveRefractionMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.4';
use constant UID_VisualAcuityMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.5';
use constant UID_SpectaclePrescriptionReportStorage => '1.2.840.10008.5.1.4.1.1.78.6';
use constant UID_OphthalmicAxialMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.78.7';
use constant UID_IntraocularLensCalculationsStorage => '1.2.840.10008.5.1.4.1.1.78.8';
use constant UID_MacularGridThicknessAndVolumeReportStorage => '1.2.840.10008.5.1.4.1.1.79.1';
use constant UID_OphthalmicVisualFieldStaticPerimetryMeasurementsStorage => '1.2.840.10008.5.1.4.1.1.80.1';
use constant UID_OphthalmicThicknessMapStorage => '1.2.840.10008.5.1.4.1.1.81.1';
use constant UID_CornealTopographyMapStorage => '1.2.840.10008.5.1.4.1.1.82.1';
use constant UID_BasicTextSRStorage => '1.2.840.10008.5.1.4.1.1.88.11';
use constant UID_EnhancedSRStorage => '1.2.840.10008.5.1.4.1.1.88.22';
use constant UID_ComprehensiveSRStorage => '1.2.840.10008.5.1.4.1.1.88.33';
use constant UID_Comprehensive3DSRStorage => '1.2.840.10008.5.1.4.1.1.88.34';
use constant UID_ExtensibleSRStorage => '1.2.840.10008.5.1.4.1.1.88.35';
use constant UID_ProcedureLogStorage => '1.2.840.10008.5.1.4.1.1.88.40';
use constant UID_MammographyCADSRStorage => '1.2.840.10008.5.1.4.1.1.88.50';
use constant UID_KeyObjectSelectionDocumentStorage => '1.2.840.10008.5.1.4.1.1.88.59';
use constant UID_ChestCADSRStorage => '1.2.840.10008.5.1.4.1.1.88.65';
use constant UID_XRayRadiationDoseSRStorage => '1.2.840.10008.5.1.4.1.1.88.67';
use constant UID_RadiopharmaceuticalRadiationDoseSRStorage => '1.2.840.10008.5.1.4.1.1.88.68';
use constant UID_ColonCADSRStorage => '1.2.840.10008.5.1.4.1.1.88.69';
use constant UID_ImplantationPlanSRStorage => '1.2.840.10008.5.1.4.1.1.88.70';
use constant UID_AcquisitionContextSRStorage => '1.2.840.10008.5.1.4.1.1.88.71';
use constant UID_SimplifiedAdultEchoSRStorage => '1.2.840.10008.5.1.4.1.1.88.72';
use constant UID_PatientRadiationDoseSRStorage => '1.2.840.10008.5.1.4.1.1.88.73';
use constant UID_PlannedImagingAgentAdministrationSRStorage => '1.2.840.10008.5.1.4.1.1.88.74';
use constant UID_PerformedImagingAgentAdministrationSRStorage => '1.2.840.10008.5.1.4.1.1.88.75';
use constant UID_EnhancedXRayRadiationDoseSRStorage => '1.2.840.10008.5.1.4.1.1.88.76';
use constant UID_WaveformAnnotationSRStorage => '1.2.840.10008.5.1.4.1.1.88.77';
use constant UID_ContentAssessmentResultsStorage => '1.2.840.10008.5.1.4.1.1.90.1';
use constant UID_MicroscopyBulkSimpleAnnotationsStorage => '1.2.840.10008.5.1.4.1.1.91.1';
use constant UID_EncapsulatedPDFStorage => '1.2.840.10008.5.1.4.1.1.104.1';
use constant UID_EncapsulatedCDAStorage => '1.2.840.10008.5.1.4.1.1.104.2';
use constant UID_EncapsulatedSTLStorage => '1.2.840.10008.5.1.4.1.1.104.3';
use constant UID_EncapsulatedOBJStorage => '1.2.840.10008.5.1.4.1.1.104.4';
use constant UID_EncapsulatedMTLStorage => '1.2.840.10008.5.1.4.1.1.104.5';
use constant UID_PositronEmissionTomographyImageStorage => '1.2.840.10008.5.1.4.1.1.128';
use constant UID_LegacyConvertedEnhancedPETImageStorage => '1.2.840.10008.5.1.4.1.1.128.1';
use constant UID_RETIRED_StandalonePETCurveStorage => '1.2.840.10008.5.1.4.1.1.129';
use constant UID_EnhancedPETImageStorage => '1.2.840.10008.5.1.4.1.1.130';
use constant UID_BasicStructuredDisplayStorage => '1.2.840.10008.5.1.4.1.1.131';
use constant UID_CTDefinedProcedureProtocolStorage => '1.2.840.10008.5.1.4.1.1.200.1';
use constant UID_CTPerformedProcedureProtocolStorage => '1.2.840.10008.5.1.4.1.1.200.2';
use constant UID_ProtocolApprovalStorage => '1.2.840.10008.5.1.4.1.1.200.3';
use constant UID_XADefinedProcedureProtocolStorage => '1.2.840.10008.5.1.4.1.1.200.7';
use constant UID_XAPerformedProcedureProtocolStorage => '1.2.840.10008.5.1.4.1.1.200.8';
use constant UID_RTImageStorage => '1.2.840.10008.5.1.4.1.1.481.1';
use constant UID_RTDoseStorage => '1.2.840.10008.5.1.4.1.1.481.2';
use constant UID_RTStructureSetStorage => '1.2.840.10008.5.1.4.1.1.481.3';
use constant UID_RTBeamsTreatmentRecordStorage => '1.2.840.10008.5.1.4.1.1.481.4';
use constant UID_RTPlanStorage => '1.2.840.10008.5.1.4.1.1.481.5';
use constant UID_RTBrachyTreatmentRecordStorage => '1.2.840.10008.5.1.4.1.1.481.6';
use constant UID_RTTreatmentSummaryRecordStorage => '1.2.840.10008.5.1.4.1.1.481.7';
use constant UID_RTIonPlanStorage => '1.2.840.10008.5.1.4.1.1.481.8';
use constant UID_RTIonBeamsTreatmentRecordStorage => '1.2.840.10008.5.1.4.1.1.481.9';
use constant UID_RTPhysicianIntentStorage => '1.2.840.10008.5.1.4.1.1.481.10';
use constant UID_RTSegmentAnnotationStorage => '1.2.840.10008.5.1.4.1.1.481.11';
use constant UID_RTRadiationSetStorage => '1.2.840.10008.5.1.4.1.1.481.12';
use constant UID_CArmPhotonElectronRadiationStorage => '1.2.840.10008.5.1.4.1.1.481.13';
use constant UID_TomotherapeuticRadiationStorage => '1.2.840.10008.5.1.4.1.1.481.14';
use constant UID_RoboticArmRadiationStorage => '1.2.840.10008.5.1.4.1.1.481.15';
use constant UID_RTRadiationRecordSetStorage => '1.2.840.10008.5.1.4.1.1.481.16';
use constant UID_RTRadiationSalvageRecordStorage => '1.2.840.10008.5.1.4.1.1.481.17';
use constant UID_TomotherapeuticRadiationRecordStorage => '1.2.840.10008.5.1.4.1.1.481.18';
use constant UID_CArmPhotonElectronRadiationRecordStorage => '1.2.840.10008.5.1.4.1.1.481.19';
use constant UID_RoboticRadiationRecordStorage => '1.2.840.10008.5.1.4.1.1.481.20';
use constant UID_RTRadiationSetDeliveryInstructionStorage => '1.2.840.10008.5.1.4.1.1.481.21';
use constant UID_RTTreatmentPreparationStorage => '1.2.840.10008.5.1.4.1.1.481.22';
use constant UID_EnhancedRTImageStorage => '1.2.840.10008.5.1.4.1.1.481.23';
use constant UID_EnhancedContinuousRTImageStorage => '1.2.840.10008.5.1.4.1.1.481.24';
use constant UID_RTPatientPositionAcquisitionInstructionStorage => '1.2.840.10008.5.1.4.1.1.481.25';
use constant UID_RTBeamsDeliveryInstructionStorage => '1.2.840.10008.5.1.4.34.7';
use constant UID_RTBrachyApplicationSetupDeliveryInstructionStorage => '1.2.840.10008.5.1.4.34.10';

# DICOMDIR (was UID_BasicDirectoryStorageSOPClass in DCMTK versions prior to 3.5.3)
use constant UID_MediaStorageDirectoryStorage => '1.2.840.10008.1.3.10';

# DICOS Storage
use constant UID_DICOS_CTImageStorage => '1.2.840.10008.5.1.4.1.1.501.1';
use constant UID_DICOS_DigitalXRayImageStorageForPresentation => '1.2.840.10008.5.1.4.1.1.501.2.1';
use constant UID_DICOS_DigitalXRayImageStorageForProcessing => '1.2.840.10008.5.1.4.1.1.501.2.2';
use constant UID_DICOS_ThreatDetectionReportStorage => '1.2.840.10008.5.1.4.1.1.501.3';
use constant UID_DICOS_2DAITStorage => '1.2.840.10008.5.1.4.1.1.501.4';
use constant UID_DICOS_3DAITStorage => '1.2.840.10008.5.1.4.1.1.501.5';
use constant UID_DICOS_QuadrupoleResonanceStorage => '1.2.840.10008.5.1.4.1.1.501.6';

# DICONDE Storage
use constant UID_DICONDE_EddyCurrentImageStorage => '1.2.840.10008.5.1.4.1.1.601.1';
use constant UID_DICONDE_EddyCurrentMultiframeImageStorage => '1.2.840.10008.5.1.4.1.1.601.2';
use constant UID_DICONDE_ThermographyImageStorage => '1.2.840.10008.5.1.4.1.1.601.3';
use constant UID_DICONDE_ThermographyMultiFrameImageStorage => '1.2.840.10008.5.1.4.1.1.601.4';
use constant UID_DICONDE_UltrasoundWaveformStorage => '1.2.840.10008.5.1.4.1.1.601.5';

# Query/Retrieve
use constant UID_FINDPatientRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.1.1';
use constant UID_MOVEPatientRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.1.2';
use constant UID_GETPatientRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.1.3';
use constant UID_FINDStudyRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.2.1';
use constant UID_MOVEStudyRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.2.2';
use constant UID_GETStudyRootQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.2.3';
use constant UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.3.1';
use constant UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.3.2';
use constant UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel => '1.2.840.10008.5.1.4.1.2.3.3';
use constant UID_MOVECompositeInstanceRootRetrieve => '1.2.840.10008.5.1.4.1.2.4.2';
use constant UID_GETCompositeInstanceRootRetrieve => '1.2.840.10008.5.1.4.1.2.4.3';
use constant UID_GETCompositeInstanceRetrieveWithoutBulkData => '1.2.840.10008.5.1.4.1.2.5.3';

# Modality Worklist
use constant UID_FINDModalityWorklistInformationModel => '1.2.840.10008.5.1.4.31';

# General Purpose Worklist
use constant UID_RETIRED_FINDGeneralPurposeWorklistInformationModel => '1.2.840.10008.5.1.4.32.1';
use constant UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass => '1.2.840.10008.5.1.4.32.2';
use constant UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass => '1.2.840.10008.5.1.4.32.3';
use constant UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass => '1.2.840.10008.5.1.4.32';

# MPPS
use constant UID_ModalityPerformedProcedureStepSOPClass => '1.2.840.10008.3.1.2.3.3';
use constant UID_ModalityPerformedProcedureStepRetrieveSOPClass => '1.2.840.10008.3.1.2.3.4';
use constant UID_ModalityPerformedProcedureStepNotificationSOPClass => '1.2.840.10008.3.1.2.3.5';

# Radiotherapy
use constant UID_RTConventionalMachineVerification => '1.2.840.10008.5.1.4.34.8';
use constant UID_RTIonMachineVerification => '1.2.840.10008.5.1.4.34.9';

# Unified Worklist and Procedure Step
use constant UID_UnifiedWorklistAndProcedureStepServiceClass => '1.2.840.10008.5.1.4.34.6';
use constant UID_UnifiedProcedureStepPushSOPClass => '1.2.840.10008.5.1.4.34.6.1';
use constant UID_UnifiedProcedureStepWatchSOPClass => '1.2.840.10008.5.1.4.34.6.2';
use constant UID_UnifiedProcedureStepPullSOPClass => '1.2.840.10008.5.1.4.34.6.3';
use constant UID_UnifiedProcedureStepEventSOPClass => '1.2.840.10008.5.1.4.34.6.4';
use constant UID_UnifiedProcedureStepQuerySOPClass => '1.2.840.10008.5.1.4.34.6.5';
use constant UID_UPSGlobalSubscriptionSOPInstance => '1.2.840.10008.5.1.4.34.5';
use constant UID_UPSFilteredGlobalSubscriptionSOPInstance => '1.2.840.10008.5.1.4.34.5.1';

# Storage Commitment
use constant UID_StorageCommitmentPushModelSOPClass => '1.2.840.10008.1.20.1';
use constant UID_StorageCommitmentPushModelSOPInstance => '1.2.840.10008.1.20.1.1';
use constant UID_RETIRED_StorageCommitmentPullModelSOPClass => '1.2.840.10008.1.20.2';
use constant UID_RETIRED_StorageCommitmentPullModelSOPInstance => '1.2.840.10008.1.20.2.1';

# Hanging Protocol Storage and Query/Retrieve
use constant UID_HangingProtocolStorage => '1.2.840.10008.5.1.4.38.1';
use constant UID_FINDHangingProtocolInformationModel => '1.2.840.10008.5.1.4.38.2';
use constant UID_MOVEHangingProtocolInformationModel => '1.2.840.10008.5.1.4.38.3';
use constant UID_GETHangingProtocolInformationModel => '1.2.840.10008.5.1.4.38.4';

# Relevant Patient Information Query
use constant UID_RelevantPatientInformationQuery_Prefix => '1.2.840.10008.5.1.4.37.';
use constant UID_GeneralRelevantPatientInformationQuery => '1.2.840.10008.5.1.4.37.1';
use constant UID_BreastImagingRelevantPatientInformationQuery => '1.2.840.10008.5.1.4.37.2';
use constant UID_CardiacRelevantPatientInformationQuery => '1.2.840.10008.5.1.4.37.3';

# Color Palette Storage and Query/Retrieve
use constant UID_ColorPaletteStorage => '1.2.840.10008.5.1.4.39.1';
use constant UID_FINDColorPaletteInformationModel => '1.2.840.10008.5.1.4.39.2';
use constant UID_MOVEColorPaletteInformationModel => '1.2.840.10008.5.1.4.39.3';
use constant UID_GETColorPaletteInformationModel => '1.2.840.10008.5.1.4.39.4';

# Implant Template Storage and Query/Retrieve
use constant UID_GenericImplantTemplateStorage => '1.2.840.10008.5.1.4.43.1';
use constant UID_FINDGenericImplantTemplateInformationModel => '1.2.840.10008.5.1.4.43.2';
use constant UID_MOVEGenericImplantTemplateInformationModel => '1.2.840.10008.5.1.4.43.3';
use constant UID_GETGenericImplantTemplateInformationModel => '1.2.840.10008.5.1.4.43.4';

use constant UID_ImplantAssemblyTemplateStorage => '1.2.840.10008.5.1.4.44.1';
use constant UID_FINDImplantAssemblyTemplateInformationModel => '1.2.840.10008.5.1.4.44.2';
use constant UID_MOVEImplantAssemblyTemplateInformationModel => '1.2.840.10008.5.1.4.44.3';
use constant UID_GETImplantAssemblyTemplateInformationModel => '1.2.840.10008.5.1.4.44.4';

use constant UID_ImplantTemplateGroupStorage => '1.2.840.10008.5.1.4.45.1';
use constant UID_FINDImplantTemplateGroupInformationModel => '1.2.840.10008.5.1.4.45.2';
use constant UID_MOVEImplantTemplateGroupInformationModel => '1.2.840.10008.5.1.4.45.3';
use constant UID_GETImplantTemplateGroupInformationModel => '1.2.840.10008.5.1.4.45.4';

# Defined Procedure Protocol Query/Retrieve
use constant UID_FINDDefinedProcedureProtocolInformationModel => '1.2.840.10008.5.1.4.20.1';
use constant UID_MOVEDefinedProcedureProtocolInformationModel => '1.2.840.10008.5.1.4.20.2';
use constant UID_GETDefinedProcedureProtocolInformationModel => '1.2.840.10008.5.1.4.20.3';

# Protocol Approval Query/Retrieve
use constant UID_FINDProtocolApprovalInformationModel => '1.2.840.10008.5.1.4.1.1.200.4';
use constant UID_MOVEProtocolApprovalInformationModel => '1.2.840.10008.5.1.4.1.1.200.5';
use constant UID_GETProtocolApprovalInformationModel => '1.2.840.10008.5.1.4.1.1.200.6';

# Inventory Storage, Query/Retrieve, and related Services
use constant UID_InventoryStorage => '1.2.840.10008.5.1.4.1.1.201.1';
use constant UID_FINDInventory => '1.2.840.10008.5.1.4.1.1.201.2';
use constant UID_MOVEInventory => '1.2.840.10008.5.1.4.1.1.201.3';
use constant UID_GETInventory => '1.2.840.10008.5.1.4.1.1.201.4';
use constant UID_InventoryCreation => '1.2.840.10008.5.1.4.1.1.201.5';
use constant UID_RepositoryQuery => '1.2.840.10008.5.1.4.1.1.201.6';
use constant UID_StorageManagementSOPInstance => '1.2.840.10008.5.1.4.1.1.201.1.1';

# Print Management
use constant UID_BasicFilmSessionSOPClass => '1.2.840.10008.5.1.1.1';
use constant UID_BasicFilmBoxSOPClass => '1.2.840.10008.5.1.1.2';
use constant UID_BasicGrayscaleImageBoxSOPClass => '1.2.840.10008.5.1.1.4';
use constant UID_BasicColorImageBoxSOPClass => '1.2.840.10008.5.1.1.4.1';
use constant UID_RETIRED_ReferencedImageBoxSOPClass => '1.2.840.10008.5.1.1.4.2';
use constant UID_BasicGrayscalePrintManagementMetaSOPClass => '1.2.840.10008.5.1.1.9';
use constant UID_RETIRED_ReferencedGrayscalePrintManagementMetaSOPClass => '1.2.840.10008.5.1.1.9.1';
use constant UID_PrintJobSOPClass => '1.2.840.10008.5.1.1.14';
use constant UID_BasicAnnotationBoxSOPClass => '1.2.840.10008.5.1.1.15';
use constant UID_PrinterSOPClass => '1.2.840.10008.5.1.1.16';
use constant UID_PrinterConfigurationRetrievalSOPClass => '1.2.840.10008.5.1.1.16.376';
use constant UID_PrinterSOPInstance => '1.2.840.10008.5.1.1.17';
use constant UID_PrinterConfigurationRetrievalSOPInstance => '1.2.840.10008.5.1.1.17.376';
use constant UID_BasicColorPrintManagementMetaSOPClass => '1.2.840.10008.5.1.1.18';
use constant UID_RETIRED_ReferencedColorPrintManagementMetaSOPClass => '1.2.840.10008.5.1.1.18.1';
use constant UID_VOILUTBoxSOPClass => '1.2.840.10008.5.1.1.22';
use constant UID_PresentationLUTSOPClass => '1.2.840.10008.5.1.1.23';
use constant UID_RETIRED_ImageOverlayBoxSOPClass => '1.2.840.10008.5.1.1.24';
use constant UID_RETIRED_BasicPrintImageOverlayBoxSOPClass => '1.2.840.10008.5.1.1.24.1';
use constant UID_RETIRED_PrintQueueSOPInstance => '1.2.840.10008.5.1.1.25';
use constant UID_RETIRED_PrintQueueManagementSOPClass => '1.2.840.10008.5.1.1.26';
use constant UID_RETIRED_PullPrintRequestSOPClass => '1.2.840.10008.5.1.1.31';
use constant UID_RETIRED_PullStoredPrintManagementMetaSOPClass => '1.2.840.10008.5.1.1.32';

# Detached Management
use constant UID_RETIRED_DetachedPatientManagementSOPClass => '1.2.840.10008.3.1.2.1.1';
use constant UID_RETIRED_DetachedPatientManagementMetaSOPClass => '1.2.840.10008.3.1.2.1.4';
use constant UID_RETIRED_DetachedVisitManagementSOPClass => '1.2.840.10008.3.1.2.2.1';
use constant UID_RETIRED_DetachedStudyManagementSOPClass => '1.2.840.10008.3.1.2.3.1';
use constant UID_RETIRED_DetachedResultsManagementSOPClass => '1.2.840.10008.3.1.2.5.1';
use constant UID_RETIRED_DetachedResultsManagementMetaSOPClass => '1.2.840.10008.3.1.2.5.4';
use constant UID_RETIRED_DetachedStudyManagementMetaSOPClass => '1.2.840.10008.3.1.2.5.5';
use constant UID_RETIRED_DetachedInterpretationManagementSOPClass => '1.2.840.10008.3.1.2.6.1';

# Procedure Log
use constant UID_ProceduralEventLoggingSOPClass => '1.2.840.10008.1.40';
use constant UID_ProceduralEventLoggingSOPInstance => '1.2.840.10008.1.40.1';

# Substance Administration
use constant UID_SubstanceAdministrationLoggingSOPClass => '1.2.840.10008.1.42';
use constant UID_SubstanceAdministrationLoggingSOPInstance => '1.2.840.10008.1.42.1';
use constant UID_ProductCharacteristicsQuerySOPClass => '1.2.840.10008.5.1.4.41';
use constant UID_SubstanceApprovalQuerySOPClass => '1.2.840.10008.5.1.4.42';

# Media Creation
use constant UID_MediaCreationManagementSOPClass => '1.2.840.10008.5.1.1.33';

# SOP Class Relationship Negotiation
use constant UID_StorageServiceClass => '1.2.840.10008.4.2';

# Instance Availability Notification
use constant UID_InstanceAvailabilityNotificationSOPClass => '1.2.840.10008.5.1.4.33';

# Application Hosting
use constant UID_NativeDICOMModel => '1.2.840.10008.7.1.1';
use constant UID_AbstractMultiDimensionalImageModel => '1.2.840.10008.7.1.2';

# Communication of Display Parameters
use constant UID_DisplaySystemSOPClass => '1.2.840.10008.5.1.1.40';
use constant UID_DisplaySystemSOPInstance => '1.2.840.10008.5.1.1.40.1';

# Real-Time Video
use constant UID_VideoEndoscopicImageRealTimeCommunication => '1.2.840.10008.10.1';
use constant UID_VideoPhotographicImageRealTimeCommunication => '1.2.840.10008.10.2';
use constant UID_AudioWaveformRealTimeCommunication => '1.2.840.10008.10.3';
use constant UID_RenditionSelectionDocumentRealTimeCommunication => '1.2.840.10008.10.4';

# Other
use constant UID_VerificationSOPClass => '1.2.840.10008.1.1';
use constant UID_RETIRED_BasicStudyContentNotificationSOPClass => '1.2.840.10008.1.9';
use constant UID_RETIRED_StudyComponentManagementSOPClass => '1.2.840.10008.3.1.2.3.2';

#
## All other UIDs according to DICOM standard
#

# Mapping Resources
use constant UID_DICOMContentMappingResource => '1.2.840.10008.8.1.1';

# Coding Schemes
use constant UID_DICOMControlledTerminologyCodingScheme => '1.2.840.10008.2.16.4';
use constant UID_DICOMUIDRegistryCodingScheme => '1.2.840.10008.2.6.1';

# Configuration Management LDAP UIDs
use constant UID_LDAP_dicomDeviceName => '1.2.840.10008.15.0.3.1';
use constant UID_LDAP_dicomDescription => '1.2.840.10008.15.0.3.2';
use constant UID_LDAP_dicomManufacturer => '1.2.840.10008.15.0.3.3';
use constant UID_LDAP_dicomManufacturerModelName => '1.2.840.10008.15.0.3.4';
use constant UID_LDAP_dicomSoftwareVersion => '1.2.840.10008.15.0.3.5';
use constant UID_LDAP_dicomVendorData => '1.2.840.10008.15.0.3.6';
use constant UID_LDAP_dicomAETitle => '1.2.840.10008.15.0.3.7';
use constant UID_LDAP_dicomNetworkConnectionReference => '1.2.840.10008.15.0.3.8';
use constant UID_LDAP_dicomApplicationCluster => '1.2.840.10008.15.0.3.9';
use constant UID_LDAP_dicomAssociationInitiator => '1.2.840.10008.15.0.3.10';
use constant UID_LDAP_dicomAssociationAcceptor => '1.2.840.10008.15.0.3.11';
use constant UID_LDAP_dicomHostname => '1.2.840.10008.15.0.3.12';
use constant UID_LDAP_dicomPort => '1.2.840.10008.15.0.3.13';
use constant UID_LDAP_dicomSOPClass => '1.2.840.10008.15.0.3.14';
use constant UID_LDAP_dicomTransferRole => '1.2.840.10008.15.0.3.15';
use constant UID_LDAP_dicomTransferSyntax => '1.2.840.10008.15.0.3.16';
use constant UID_LDAP_dicomPrimaryDeviceType => '1.2.840.10008.15.0.3.17';
use constant UID_LDAP_dicomRelatedDeviceReference => '1.2.840.10008.15.0.3.18';
use constant UID_LDAP_dicomPreferredCalledAETitle => '1.2.840.10008.15.0.3.19';
use constant UID_LDAP_dicomTLSCyphersuite => '1.2.840.10008.15.0.3.20';
use constant UID_LDAP_dicomAuthorizedNodeCertificateReference => '1.2.840.10008.15.0.3.21';
use constant UID_LDAP_dicomThisNodeCertificateReference => '1.2.840.10008.15.0.3.22';
use constant UID_LDAP_dicomInstalled => '1.2.840.10008.15.0.3.23';
use constant UID_LDAP_dicomStationName => '1.2.840.10008.15.0.3.24';
use constant UID_LDAP_dicomDeviceSerialNumber => '1.2.840.10008.15.0.3.25';
use constant UID_LDAP_dicomInstitutionName => '1.2.840.10008.15.0.3.26';
use constant UID_LDAP_dicomInstitutionAddress => '1.2.840.10008.15.0.3.27';
use constant UID_LDAP_dicomInstitutionDepartmentName => '1.2.840.10008.15.0.3.28';
use constant UID_LDAP_dicomIssuerOfPatientID => '1.2.840.10008.15.0.3.29';
use constant UID_LDAP_dicomPreferredCallingAETitle => '1.2.840.10008.15.0.3.30';
use constant UID_LDAP_dicomSupportedCharacterSet => '1.2.840.10008.15.0.3.31';
use constant UID_LDAP_dicomConfigurationRoot => '1.2.840.10008.15.0.4.1';
use constant UID_LDAP_dicomDevicesRoot => '1.2.840.10008.15.0.4.2';
use constant UID_LDAP_dicomUniqueAETitlesRegistryRoot => '1.2.840.10008.15.0.4.3';
use constant UID_LDAP_dicomDevice => '1.2.840.10008.15.0.4.4';
use constant UID_LDAP_dicomNetworkAE => '1.2.840.10008.15.0.4.5';
use constant UID_LDAP_dicomNetworkConnection => '1.2.840.10008.15.0.4.6';
use constant UID_LDAP_dicomUniqueAETitle => '1.2.840.10008.15.0.4.7';
use constant UID_LDAP_dicomTransferCapability => '1.2.840.10008.15.0.4.8';

# UTC Synchronization Frame of Reference
use constant UID_UniversalCoordinatedTimeSynchronizationFrameOfReference => '1.2.840.10008.15.1.1';

# Well-known Frame of References
use constant UID_TalairachBrainAtlasFrameOfReference => '1.2.840.10008.1.4.1.1';
use constant UID_SPM2T1FrameOfReference => '1.2.840.10008.1.4.1.2';
use constant UID_SPM2T2FrameOfReference => '1.2.840.10008.1.4.1.3';
use constant UID_SPM2PDFrameOfReference => '1.2.840.10008.1.4.1.4';
use constant UID_SPM2EPIFrameOfReference => '1.2.840.10008.1.4.1.5';
use constant UID_SPM2FILT1FrameOfReference => '1.2.840.10008.1.4.1.6';
use constant UID_SPM2PETFrameOfReference => '1.2.840.10008.1.4.1.7';
use constant UID_SPM2TRANSMFrameOfReference => '1.2.840.10008.1.4.1.8';
use constant UID_SPM2SPECTFrameOfReference => '1.2.840.10008.1.4.1.9';
use constant UID_SPM2GRAYFrameOfReference => '1.2.840.10008.1.4.1.10';
use constant UID_SPM2WHITEFrameOfReference => '1.2.840.10008.1.4.1.11';
use constant UID_SPM2CSFFrameOfReference => '1.2.840.10008.1.4.1.12';
use constant UID_SPM2BRAINMASKFrameOfReference => '1.2.840.10008.1.4.1.13';
use constant UID_SPM2AVG305T1FrameOfReference => '1.2.840.10008.1.4.1.14';
use constant UID_SPM2AVG152T1FrameOfReference => '1.2.840.10008.1.4.1.15';
use constant UID_SPM2AVG152T2FrameOfReference => '1.2.840.10008.1.4.1.16';
use constant UID_SPM2AVG152PDFrameOfReference => '1.2.840.10008.1.4.1.17';
use constant UID_SPM2SINGLESUBJT1FrameOfReference => '1.2.840.10008.1.4.1.18';
use constant UID_ICBM452T1FrameOfReference => '1.2.840.10008.1.4.2.1';
use constant UID_ICBMSingleSubjectMRIFrameOfReference => '1.2.840.10008.1.4.2.2';
use constant UID_IEC61217FixedCoordinateSystemFrameOfReference => '1.2.840.10008.1.4.3.1';
use constant UID_StandardRoboticArmCoordinateSystemFrameOfReference => '1.2.840.10008.1.4.3.2';
use constant UID_IEC61217TableTopCoordinateSystemFrameOfReference => '1.2.840.10008.1.4.3.3';
use constant UID_SRI24FrameOfReference => '1.2.840.10008.1.4.4.1';
use constant UID_Colin27FrameOfReference => '1.2.840.10008.1.4.5.1';
use constant UID_LPBA40AIRFrameOfReference => '1.2.840.10008.1.4.6.1';
use constant UID_LPBA40FLIRTFrameOfReference => '1.2.840.10008.1.4.6.2';
use constant UID_LPBA40SPM5FrameOfReference => '1.2.840.10008.1.4.6.3';

# Well-known SOP Instances for Color Palettes
use constant UID_HotIronColorPaletteSOPInstance => '1.2.840.10008.1.5.1';
use constant UID_PETColorPaletteSOPInstance => '1.2.840.10008.1.5.2';
use constant UID_HotMetalBlueColorPaletteSOPInstance => '1.2.840.10008.1.5.3';
use constant UID_PET20StepColorPaletteSOPInstance => '1.2.840.10008.1.5.4';
use constant UID_SpringColorPaletteSOPInstance => '1.2.840.10008.1.5.5';
use constant UID_SummerColorPaletteSOPInstance => '1.2.840.10008.1.5.6';
use constant UID_FallColorPaletteSOPInstance => '1.2.840.10008.1.5.7';
use constant UID_WinterColorPaletteSOPInstance => '1.2.840.10008.1.5.8';

#
## Private DCMTK UIDs
#

# Private SOP Class UID used to shutdown external network applications
use constant UID_PrivateShutdownSOPClass => '1.2.276.0.7230010.3.4.1915765545.18030.917282194.0';


# DRAFT SUPPLEMENTS - EXPERIMENTAL USE ONLY

#
# The following UIDs were defined in "frozen draft for trial implementation" versions
# of various DICOM supplements and are or will be changed before final text.
# Since it is likely that trial implementations exist, we leave the UIDs in the dictionary.
#

# Supplement 23 Frozen Draft (November 1997)
use constant UID_DRAFT_SRTextStorage => '1.2.840.10008.5.1.4.1.1.88.1';
use constant UID_DRAFT_SRAudioStorage => '1.2.840.10008.5.1.4.1.1.88.2';
use constant UID_DRAFT_SRDetailStorage => '1.2.840.10008.5.1.4.1.1.88.3';
use constant UID_DRAFT_SRComprehensiveStorage => '1.2.840.10008.5.1.4.1.1.88.4';

# Supplement 30 Draft 08 for Demonstration (October 1997)
use constant UID_DRAFT_WaveformStorage => '1.2.840.10008.5.1.4.1.1.9.1';

# Supplement 74 Frozen Draft (October 2007)
use constant UID_DRAFT_RTBeamsDeliveryInstructionStorage => '1.2.840.10008.5.1.4.34.1';
use constant UID_DRAFT_RTConventionalMachineVerification => '1.2.840.10008.5.1.4.34.2';
use constant UID_DRAFT_RTIonMachineVerification => '1.2.840.10008.5.1.4.34.3';

# Supplement 96 Frozen Draft (October 2007), also part of DICOM 2008 and 2009
use constant UID_DRAFT_UnifiedWorklistAndProcedureStepServiceClass => '1.2.840.10008.5.1.4.34.4';
use constant UID_DRAFT_UnifiedProcedureStepPushSOPClass => '1.2.840.10008.5.1.4.34.4.1';
use constant UID_DRAFT_UnifiedProcedureStepWatchSOPClass => '1.2.840.10008.5.1.4.34.4.2';
use constant UID_DRAFT_UnifiedProcedureStepPullSOPClass => '1.2.840.10008.5.1.4.34.4.3';
use constant UID_DRAFT_UnifiedProcedureStepEventSOPClass => '1.2.840.10008.5.1.4.34.4.4';

1;
