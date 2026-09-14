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