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

#ifndef NSSOMI_DICOM_UTILS_H
#define NSSOMI_DICOM_UTILS_H

#include <string>
#include <unordered_map>

namespace somi
{

namespace dicom
{

class Utils
{
public:
    /// types of DICOM object
    typedef enum
    {
        /// root
        ORT_root = 0,
        /// curve (retired)
        ORT_Curve = 1,
        /// film box (retired)
        ORT_FilmBox = 2,
        /// film session (retired)
        ORT_FilmSession = 3,
        /// image
        ORT_Image = 4,
        /// image box (retired)
        ORT_ImageBox = 5,
        /// interpretation (retired)
        ORT_Interpretation = 6,
        /// modality LUT (retired)
        ORT_ModalityLut = 7,
        /// MRDR (retired)
        ORT_Mrdr = 8,
        /// overlay (retired)
        ORT_Overlay = 9,
        /// patient
        ORT_Patient = 10,
        /// print queue (retired)
        ORT_PrintQueue = 11,
        /// private
        ORT_Private = 12,
        /// results
        ORT_Results = 13,
        /// series
        ORT_Series = 14,
        /// study
        ORT_Study = 15,
        /// study component (retired)
        ORT_StudyComponent = 16,
        /// topic (retired)
        ORT_Topic = 17,
        /// visit (retired)
        ORT_Visit = 18,
        /// VOI LUT (retired)
        ORT_VoiLut = 19,
        /// SR document
        ORT_SRDocument = 20,
        /// presentation state
        ORT_Presentation = 21,
        /// waveform
        ORT_Waveform = 22,
        /// RT dose
        ORT_RTDose = 23,
        /// RT structure set
        ORT_RTStructureSet = 24,
        /// RT plan
        ORT_RTPlan = 25,
        /// RT treatment record
        ORT_RTTreatRecord = 26,
        /// stored print (retired)
        ORT_StoredPrint = 27,
        /// key object selection document
        ORT_KeyObjectDoc = 28,
        /// registration
        ORT_Registration = 29,
        /// fiducial
        ORT_Fiducial = 30,
        /// raw data
        ORT_RawData = 31,
        /// spectroscopy
        ORT_Spectroscopy = 32,
        /// encapsulated document
        ORT_EncapDoc = 33,
        /// value map
        ORT_ValueMap = 34,
        /// hanging protocol
        ORT_HangingProtocol = 35,
        /// stereometric relationships
        ORT_Stereometric = 36,
        /// HL7 structured document
        ORT_HL7StrucDoc = 37,
        /// palette
        ORT_Palette = 38,
        /// surface
        ORT_Surface = 39,
        /// measurement
        ORT_Measurement = 40
    } DE_ObjectRecType;

    // get record type from SOP class
    static DE_ObjectRecType sopClassToRecordType(const std::string& sopClass);

private:
    static const std::unordered_map<std::string, DE_ObjectRecType> map;
};

/// создание нового экземпляра из класса идентификаторов DICOM UID
bool createUID(std::string& uid);

/// создание нового экземпляра из класса идентификаторов DICOM UID
std::string createUID();

}
}
#endif