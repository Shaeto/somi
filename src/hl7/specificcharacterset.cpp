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

#include <dcmtk/dcmdata/dctypes.h>
#include <somi/hl7/specificcharacterset.h>
#include <dcmtk/dcmdata/dcspchrs.h>
#include <dcmtk/ofstd/ofchrenc.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <map>
#include <string>
#include <utility>

HL7SpecificCharacterSet::HL7SpecificCharacterSet(const std::string& fromCharacterSet)
{
    // Character set conversion to UTF-8 currently uses ISO_IR 100.
    // This setting may be adjusted in the future based on application needs
    // and an additional parameter for selecting the character set will be introduced in the calling code.
    convertCharacterSet(
        mapHL7CharsetToIconvEncoding(fromCharacterSet), "ISO_IR 192", OFCharacterEncoding::TransliterateIllegalSequences);
}

std::string HL7SpecificCharacterSet::encode(const std::string& input)
{
    std::string utf8String;

    if (charset.convertString(input.c_str(), utf8String).good())
    {
        return utf8String;
    }

    return "";
}

OFCondition HL7SpecificCharacterSet::convertCharacterSet(
    const std::string& fromCharset, const std::string& toCharset, size_t flags)
{
    OFCondition status = charset.selectCharacterSet(fromCharset, toCharset);
    if (status.good())
    {
        if (flags & DCMTypes::CF_discardIllegal)
            charset.setConversionFlags(OFCharacterEncoding::DiscardIllegalSequences);
        if (flags & DCMTypes::CF_transliterate)
            charset.setConversionFlags(OFCharacterEncoding::TransliterateIllegalSequences);
    }
    return status;
}

const std::map<std::string, std::string> HL7SpecificCharacterSet::mapHl7ToDicomCharset = {
    // ASCII
    { "ASCII", "ISO_IR 6" },
    { "US-ASCII", "ISO_IR 6" },
    { "ANSI_X3.4-1968", "ISO_IR 6" },
    { "ISO646-US", "ISO_IR 6" },
    { "ISO_646.IRV:1991", "ISO_IR 6" },
    // Latin-1
    { "8859/1", "ISO_IR 100" },
    { "ISO 8859-1", "ISO_IR 100" },
    { "ISO-8859-1", "ISO_IR 100" },
    { "LATIN1", "ISO_IR 100" },
    // Latin-2
    { "8859/2", "ISO_IR 101" },
    { "ISO 8859-2", "ISO_IR 101" },
    { "ISO-8859-2", "ISO_IR 101" },
    { "LATIN2", "ISO_IR 101" },
    // Latin-3
    { "8859/3", "ISO_IR 109" },
    { "ISO 8859-3", "ISO_IR 109" },
    { "ISO-8859-3", "ISO_IR 109" },
    { "LATIN3", "ISO_IR 109" },
    // Latin-4
    { "8859/4", "ISO_IR 110" },
    { "ISO 8859-4", "ISO_IR 110" },
    { "ISO-8859-4", "ISO_IR 110" },
    { "LATIN4", "ISO_IR 110" },
    // Cyrillic
    { "8859/5", "ISO_IR 144" },
    { "ISO 8859-5", "ISO_IR 144" },
    { "ISO-8859-5", "ISO_IR 144" },
    { "CYRILLIC", "ISO_IR 144" },
    // Arabic
    { "8859/6", "ISO_IR 127" },
    { "ISO 8859-6", "ISO_IR 127" },
    { "ISO-8859-6", "ISO_IR 127" },
    { "ARABIC", "ISO_IR 127" },
    // Greek
    { "8859/7", "ISO_IR 126" },
    { "ISO 8859-7", "ISO_IR 126" },
    { "ISO-8859-7", "ISO_IR 126" },
    { "GREEK", "ISO_IR 126" },
    // Hebrew
    { "8859/8", "ISO_IR 138" },
    { "ISO 8859-8", "ISO_IR 138" },
    { "ISO-8859-8", "ISO_IR 138" },
    { "HEBREW", "ISO_IR 138" },
    // Latin-5 (Turkish)
    { "8859/9", "ISO_IR 148" },
    { "ISO 8859-9", "ISO_IR 148" },
    { "ISO-8859-9", "ISO_IR 148" },
    { "LATIN5", "ISO_IR 148" },
    // Latin-6 (Nordic)
    { "8859/10", "ISO_IR 157" },
    { "ISO 8859-10", "ISO_IR 157" },
    { "ISO-8859-10", "ISO_IR 157" },
    { "LATIN6", "ISO_IR 157" },
    // Thai
    { "8859/11", "ISO_IR 166" },
    { "ISO 8859-11", "ISO_IR 166" },
    { "ISO-8859-11", "ISO_IR 166" },
    { "TIS-620", "ISO_IR 166" },
    // Latin-7 (Baltic Rim)
    { "8859/13", "ISO_IR 179" },
    { "ISO 8859-13", "ISO_IR 179" },
    { "ISO-8859-13", "ISO_IR 179" },
    { "LATIN7", "ISO_IR 179" },
    // Latin-8 (Celtic)
    { "8859/14", "ISO_IR 199" },
    { "ISO 8859-14", "ISO_IR 199" },
    { "ISO-8859-14", "ISO_IR 199" },
    { "LATIN8", "ISO_IR 199" },
    // Latin-9
    { "8859/15", "ISO_IR 203" },
    { "ISO 8859-15", "ISO_IR 203" },
    { "ISO-8859-15", "ISO_IR 203" },
    { "LATIN9", "ISO_IR 203" },
    // Latin-10 (South-Eastern Europe)
    { "8859/16", "ISO_IR 226" },
    { "ISO 8859-16", "ISO_IR 226" },
    { "ISO-8859-16", "ISO_IR 226" },
    { "LATIN10", "ISO_IR 226" },
    // UTF-8
    { "UNICODE", "ISO_IR 192" },
    { "UNICODE UTF-8", "ISO_IR 192" },
    { "UTF-8", "ISO_IR 192" },
    { "ISO 10646-1", "ISO_IR 192" },
    { "ISO-10646-UCS-2", "ISO_IR 192" },
    { "ISO-10646-UCS-4", "ISO_IR 192" },
    // GB18030 (Chinese)
    { "GB18030", "GB18030" },
    { "GB 18030-2000", "GB18030" },
    { "GB18030-2000", "GB18030" },
    { "GB18030-2005", "GB18030" },
    // GB2312 (Chinese)
    { "GB2312", "ISO_IR 58" },
    { "GB2312-1980", "ISO_IR 58" },
    { "ISO IR58", "ISO_IR 58" },
    // BIG5 (Chinese)
    { "BIG5", "BIG5" },
    { "BIG-5", "BIG5" },
    { "BIG5-HKSCS", "BIG5" },
    // Shift-JIS (Japanese)
    { "SHIFT_JIS", "ISO 2022 IR 13\\ISO 2022 IR 87" },
    { "SHIFT-JIS", "ISO 2022 IR 13\\ISO 2022 IR 87" },
    { "CP932", "ISO 2022 IR 13\\ISO 2022 IR 87" },
    // EUC-JP (Japanese)
    { "EUC-JP", "ISO 2022 IR 13\\ISO 2022 IR 87\\ISO 2022 IR 159" },
    // EUC-KR (Korean)
    { "EUC-KR", "ISO 2022 IR 149" },
    // ISO 2022 code extensions
    { "ISO-2022-JP", "ISO 2022 IR 13\\ISO 2022 IR 87" },
    { "ISO-2022-KR", "ISO 2022 IR 149" },
    { "ISO-2022-CN", "ISO 2022 IR 58" },
};

std::string HL7SpecificCharacterSet::mapHL7CharsetToIconvEncoding(const std::string& hl7Charset)
{
    auto it = mapHl7ToDicomCharset.find(hl7Charset);
    if (it != mapHl7ToDicomCharset.end())
    {
        return it->second;
    }
    else
    {
        return "";
    }
}
