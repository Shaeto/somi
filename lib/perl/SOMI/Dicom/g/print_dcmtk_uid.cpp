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

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcxfer.h>

#include <iostream>
#include <vector>
#include <algorithm>

// утилита генерации списка и описания набора идентификаторов DICOM

std::ostream& operator<<(std::ostream& os, const E_StorageSOPClassType& v)
{
    switch (v)
    {
        case ESSC_Patient:
            std::cout << "Patient";
            break;
        case ESSC_NonPatient:
            std::cout << "NonPatient";
            break;
        case ESSC_Image:
            std::cout << "Image";
            break;
        case ESSC_All:
            std::cout << "All";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const E_UIDStandard& v)
{
    switch (v)
    {
        case EUS_DICOM:
            std::cout << "DICOM";
            break;
        case EUS_DICOS:
            std::cout << "DICOS";
            break;
        case EUS_DICONDE:
            std::cout << "DICONDE";
            break;
        case EUS_other:
            std::cout << "other";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const E_UIDValidity& v)
{
    switch (v)
    {
        case EUV_Standard:
            std::cout << "Standard";
            break;
        case EUV_Retired:
            std::cout << "Retired";
            break;
        case EUV_Draft:
            std::cout << "Draft";
            break;
        case EUV_Private:
            std::cout << "Private";
            break;
        case EUV_other:
            std::cout << "other";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const E_UIDType& v)
{
    switch (v)
    {
        case EUT_ApplicationContextName:
            std::cout << "ApplicationContextName";
            break;
        case EUT_TransferSyntax:
            std::cout << "TransferSyntax";
            break;
        case EUT_ServiceClass:
            std::cout << "ServiceClass";
            break;
        case EUT_SOPClass:
            std::cout << "SOPClass";
            break;
        case EUT_MetaSOPClass:
            std::cout << "MetaSOPClass";
            break;
        case EUT_SOPInstance:
            std::cout << "SOPInstance";
            break;
        case EUT_CodingScheme:
            std::cout << "CodingScheme";
            break;
        case EUT_ContextGroup:
            std::cout << "ContextGroup";
            break;
        case EUT_MappingResource:
            std::cout << "MappingResource";
            break;
        case EUT_FrameOfReference:
            std::cout << "FrameOfReference";
            break;
        case EUT_ApplicationHosting:
            std::cout << "ApplicationHosting";
            break;
        case EUT_LDAP:
            std::cout << "LDAP";
            break;
        case EUT_other:
            std::cout << "other";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const E_UIDSubType& v)
{
    switch (v)
    {
        case EUST_Storage:
            std::cout << "Storage";
            break;
        case EUST_QueryRetrieve:
            std::cout << "QueryRetrieve";
            break;
        case EUST_Worklist:
            std::cout << "Worklist";
            break;
        case EUST_PrintManagement:
            std::cout << "PrintManagement";
            break;
        case EUST_ColorPalette:
            std::cout << "ColorPalette";
            break;
        case EUST_other:
            std::cout << "other";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const E_UIDIODType& v)
{
    switch (v)
    {
        case EUIT_Image:
            std::cout << "Image";
            break;
        case EUIT_PresentationState:
            std::cout << "PresentationState";
            break;
        case EUIT_StructuredReport:
            std::cout << "StructuredReport";
            break;
        case EUIT_Waveform:
            std::cout << "Waveform";
            break;
        case EUIT_Encapsulated:
            std::cout << "Encapsulated";
            break;
        case EUIT_other:
            std::cout << "other";
            break;
    }

    return os;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <UID>", argv[0]);
        return -1;
    }

    const char* sopClassUID = argv[1];

    std::string prefix = "\t\t";

    const char* name = dcmFindNameOfUID(sopClassUID);
    if (!name)
        return -1;

    std::cout << prefix << "id => '" << name << "'";

    const char* keyword = dcmFindKeywordOfUID(sopClassUID);
    if (keyword)
        std::cout << "," << std::endl << prefix << "keyword => '" << keyword << "'";

    DcmUIDProperties properties;

    if (dcmGetPropertiesOfUID(sopClassUID, properties))
    {
        std::cout << "," << std::endl << prefix << "standard => '" << properties.standard << "'";
        std::cout << "," << std::endl << prefix << "validity => '" << properties.validity << "'";
        std::cout << "," << std::endl << prefix << "uidType => '" << properties.uidType << "'";
        std::cout << "," << std::endl << prefix << "subType => '" << properties.subType << "'";
        std::cout << "," << std::endl << prefix << "iodType => '" << properties.iodType << "'";

        if (properties.otherFlags & UID_PROP_NON_PATIENT)
            std::cout << "," << std::endl << prefix << "NonPatient => 1";
        if (properties.otherFlags & UID_PROP_NO_DIR_RECORD)
            std::cout << "," << std::endl << prefix << "NoDirRecord => 1";
        if (properties.otherFlags & UID_PROP_ENHANCED_MF)
            std::cout << "," << std::endl << prefix << "EnhancedMF => 1";
    }

    const char* modality = dcmSOPClassUIDToModality(sopClassUID);
    if (modality)
        std::cout << "," << std::endl << prefix << "modality => '" << modality << "'";

    unsigned long averageSize = dcmGuessModalityBytes(sopClassUID);
    if (averageSize && averageSize != 1048576)
        std::cout << "," << std::endl << prefix << "averageSize => " << averageSize;

    DcmXfer xfer(sopClassUID);

    if (xfer.isValid())
    {
        std::cout << "," << std::endl << prefix << "name => '" << xfer.getXferName() << "'";

        if (xfer.isPixelDataLossyCompressed())
        {
            std::cout << "," << std::endl << prefix << "compressed => 1";
            std::cout << "," << std::endl << prefix << "lossy => 1";
        }
        else if (xfer.isPixelDataLosslessCompressed())
        {
            std::cout << "," << std::endl << prefix << "compressed => 1";
            std::cout << "," << std::endl << prefix << "lossless => 1";
        }
    }
    else
    {
        std::string fname, nl;

        const char* p = name;
        while (*p)
        {
            if (std::islower(*p) && nl.length() && std::isupper(nl.back()))
            {
                if (nl.length() > 1)
                {
                    if (fname.length())
                        fname += " ";
                    fname += nl.substr(0, nl.length() - 1);
                    nl = nl.back();
                }
                nl += *p;
            } else if (std::isupper(*p) && nl.length() && std::islower(nl.back()))
            {
                if (nl.length())
                {
                    if (fname.length())
                        fname += " ";
                    fname += nl;
                    nl.clear();
                }
                nl += *p;
            }
            else if (*p == '_')
            {
                if (nl.length())
                {
                    if (fname.length())
                        fname += " ";
                    fname += nl;
                    nl.clear();
                }
            }
            else if (*p == ':')
            {
                if (nl.length())
                {
                    if (fname.length())
                        fname += ", ";
                    fname += nl;
                    nl.clear();
                }
            } else {
                nl += *p;
            }
            p++;
        }
        if (nl.length())
        {
            if (fname.length())
                fname += " ";
            fname += nl;
        }

        if (fname.length())
            std::cout << "," << std::endl << prefix << "name => '" << fname << "'";
    }

    std::cout << std::endl;

    return 0;
}
