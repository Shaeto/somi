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

#ifndef HL7SPECIFICCHARACTERSET_H
#define HL7SPECIFICCHARACTERSET_H

#include <dcmtk/ofstd/ofstring.h>
#include <dcmtk/dcmdata/dcspchrs.h>

class HL7SpecificCharacterSet
{
public:
    /**
     * @brief Constructs an HL7SpecificCharacterSet object.
     * Initializes necessary settings for character set handling.
     */
    explicit HL7SpecificCharacterSet(const std::string& fromCharacterSet);

    /**
     * @brief Converts the given input string to UTF-8.
     * Uses the configured character set to perform the conversion to UTF-8 encoding.
     * @param input - The string to be converted.
     * @return A string containing the encoded result, or an empty string on failure.
     */
    std::string encode(const std::string& input);

private:
    /**
     * Maps an HL7 character set identifier to an iconv encoding name.
     * @param hl7Charset - The HL7 character set identifier.
     * @return The corresponding iconv encoding name, or an empty string if not found.
     */
    std::string mapHL7CharsetToIconvEncoding(const std::string& hl7Charset);

    /**
     * Sets up parameters for character set conversion between specified character sets,
     * with optional flags for handling illegal sequences. This configures the `DcmSpecificCharacterSet charset`
     * for future character encoding transformations.
     * @param fromCharset - The source character set identifier.
     * @param toCharset - The target character set identifier (e.g., "ISO_IR 192" for UTF-8).
     * @param flags - Flags controlling conversion behavior, such as transliteration or discarding illegal sequences.
     * @return The result of the setup operation, represented as an OFCondition.
     */
    OFCondition convertCharacterSet(const std::string& fromCharset, const std::string& toCharset, size_t flags);

private:
    static const std::map<std::string, std::string> mapHl7ToDicomCharset;
    DcmSpecificCharacterSet charset;
};

#endif  // HL7SPECIFICCHARACTERSET_H
