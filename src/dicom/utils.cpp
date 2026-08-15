/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <somi/dicom/utils.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <utility>

namespace somi
{

namespace dicom
{

const std::unordered_map<std::string, Utils::DE_ObjectRecType> Utils::map
    = { { UID_RETIRED_StandaloneOverlayStorage, Utils::ORT_Overlay },

          { UID_RETIRED_StandaloneModalityLUTStorage, ORT_ModalityLut },

          { UID_RETIRED_StandaloneVOILUTStorage, ORT_VoiLut },

          { UID_RETIRED_StandaloneCurveStorage, ORT_Curve },
          { UID_RETIRED_StandalonePETCurveStorage, ORT_Curve },

          { UID_BasicTextSRStorage, ORT_SRDocument },
          { UID_EnhancedSRStorage, ORT_SRDocument },
          { UID_ComprehensiveSRStorage, ORT_SRDocument },
          { UID_ProcedureLogStorage, ORT_SRDocument },
          { UID_MammographyCADSRStorage, ORT_SRDocument },
          { UID_ChestCADSRStorage, ORT_SRDocument },
          { UID_XRayRadiationDoseSRStorage, ORT_SRDocument },
          { UID_ColonCADSRStorage, ORT_SRDocument },
          { UID_SpectaclePrescriptionReportStorage, ORT_SRDocument },
          { UID_MacularGridThicknessAndVolumeReportStorage, ORT_SRDocument },
          { UID_ExtensibleSRStorage, ORT_SRDocument },

          { UID_GrayscaleSoftcopyPresentationStateStorage, ORT_Presentation },
          { UID_ColorSoftcopyPresentationStateStorage, ORT_Presentation },
          { UID_PseudoColorSoftcopyPresentationStateStorage, ORT_Presentation },
          { UID_BlendingSoftcopyPresentationStateStorage, ORT_Presentation },
          { UID_XAXRFGrayscaleSoftcopyPresentationStateStorage, ORT_Presentation },
          { UID_BasicStructuredDisplayStorage, ORT_Presentation },

          { UID_TwelveLeadECGWaveformStorage, ORT_Waveform },
          { UID_GeneralECGWaveformStorage, ORT_Waveform },
          { UID_AmbulatoryECGWaveformStorage, ORT_Waveform },
          { UID_HemodynamicWaveformStorage, ORT_Waveform },
          { UID_CardiacElectrophysiologyWaveformStorage, ORT_Waveform },
          { UID_BasicVoiceAudioWaveformStorage, ORT_Waveform },
          { UID_GeneralAudioWaveformStorage, ORT_Waveform },
          { UID_ArterialPulseWaveformStorage, ORT_Waveform },
          { UID_RespiratoryWaveformStorage, ORT_Waveform },

          { UID_RTDoseStorage, ORT_RTDose },

          { UID_RTStructureSetStorage, ORT_RTStructureSet },

          { UID_RTPlanStorage, ORT_RTPlan },
          { UID_RTIonPlanStorage, ORT_RTPlan },

          { UID_RTBeamsTreatmentRecordStorage, ORT_RTTreatRecord },
          { UID_RTBrachyTreatmentRecordStorage, ORT_RTTreatRecord },
          { UID_RTTreatmentSummaryRecordStorage, ORT_RTTreatRecord },
          { UID_RTIonBeamsTreatmentRecordStorage, ORT_RTTreatRecord },

          { UID_RETIRED_StoredPrintStorage, ORT_StoredPrint },

          { UID_KeyObjectSelectionDocumentStorage, ORT_KeyObjectDoc },

          { UID_SpatialRegistrationStorage, ORT_Registration },
          { UID_DeformableSpatialRegistrationStorage, ORT_Registration },

          { UID_SpatialFiducialsStorage, ORT_Fiducial },

          { UID_RawDataStorage, ORT_RawData },

          { UID_MRSpectroscopyStorage, ORT_Spectroscopy },

          { UID_EncapsulatedPDFStorage, ORT_EncapDoc },
          { UID_EncapsulatedCDAStorage, ORT_EncapDoc },

          { UID_RealWorldValueMappingStorage, ORT_ValueMap },

          { UID_HangingProtocolStorage, ORT_HangingProtocol },

          { UID_StereometricRelationshipStorage, ORT_Stereometric },

          { UID_ColorPaletteStorage, ORT_Palette },

          { UID_SurfaceSegmentationStorage, ORT_Surface },

          { UID_LensometryMeasurementsStorage, ORT_Measurement },
          { UID_AutorefractionMeasurementsStorage, ORT_Measurement },
          { UID_KeratometryMeasurementsStorage, ORT_Measurement },
          { UID_SubjectiveRefractionMeasurementsStorage, ORT_Measurement },
          { UID_VisualAcuityMeasurementsStorage, ORT_Measurement },
          { UID_OphthalmicAxialMeasurementsStorage, ORT_Measurement },
          { UID_IntraocularLensCalculationsStorage, ORT_Measurement },
          { UID_OphthalmicVisualFieldStaticPerimetryMeasurementsStorage, ORT_Measurement } };

// get record type from SOP class
Utils::DE_ObjectRecType Utils::sopClassToRecordType(const std::string& sopClass)
{
    const auto& r = map.find(sopClass);
    if (r != map.end())
        return r->second;

    return ORT_Image;
}

bool createUID(std::string& uid)
{
    char uid_[128];
    uid = dcmGenerateUniqueIdentifier(uid_);
    return !uid.empty();
}

std::string createUID()
{
    std::string uid;

    if (!createUID(uid))
    {
        return "";
    }
    return uid;
}

}
}