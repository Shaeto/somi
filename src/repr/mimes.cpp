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

#include <string>
#include <somi/representation/mimes.h>

namespace somi
{
namespace repr
{

std::string to_string(const DocumentType _type)
{
    switch (_type)
    {
        case DocumentType::ApplicationDicom:
            return "application/dicom";
        case DocumentType::ApplicationOctetStream:
            return "application/octet-stream";
        case DocumentType::ApplicationDicomJSON:
            return "application/dicom+json";
        case DocumentType::ApplicationDicomXML:
            return "application/dicom+xml";
        case DocumentType::ThumbnailJPEG:
            return "image/jpeg";
        case DocumentType::ThumbnailPNG:
            return "image/png";
        case DocumentType::ImageJPEG:
            return "image/jpeg";
        case DocumentType::ImageDicomRLE:
            return "image/dicom-rle";
        case DocumentType::ImageJLS:
            return "image/jls";
        case DocumentType::ImageJP2:
            return "image/jp2";
        case DocumentType::ImageJPX:
            return "image/jpx";
        case DocumentType::ImagePNG:
            return "image/png";
        default:
            break;
    }
    return "Uknown";
}

DocumentType from_string(const std::string _name)
{
    if (_name == "application/dicom")
    {
        return DocumentType::ApplicationDicom;
    }
    else if (_name == "application/octet-stream")
    {
        return DocumentType::ApplicationOctetStream;
    }
    else if (_name == "application/dicom+json")
    {
        return DocumentType::ApplicationDicomJSON;
    }
    else if (_name == "application/dicom+xml")
    {
        return DocumentType::ApplicationDicomXML;
    }
    else if (_name == "image/jpeg")
    {
        return DocumentType::ImageJPEG;
    }
    else if (_name == "image/dicom-rle")
    {
        return DocumentType::ImageDicomRLE;
    }
    else if (_name == "image/jls")
    {
        return DocumentType::ImageJLS;
    }
    else if (_name == "image/jp2")
    {
        return DocumentType::ImageJP2;
    }
    else if (_name == "image/jpx")
    {
        return DocumentType::ImageJPX;
    }
    else if (_name == "image/png")
    {
        return DocumentType::ImagePNG;
    }
    else
    {
        return DocumentType::Unknown;
    }
}

}
}