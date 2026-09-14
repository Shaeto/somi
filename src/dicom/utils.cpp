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