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
