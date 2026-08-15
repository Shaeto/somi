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

#ifndef NSSOMI_DOCUMENTS_CONTENT_TYPE_H
#define NSSOMI_DOCUMENTS_CONTENT_TYPE_H

#include <string>
#include <map>

namespace somi
{

namespace document
{

/// class repesenting Content-Type of the document data
class ContentType {
public:
    /// constructor
    ContentType() {}
    ContentType(std::string s);

    /** get the document MIME Type (type/subtype)
     * @return string
     */
    const std::string & mime_type() const
    {
	return m_mime_type;
    }

    /** get the document MIME Type parameters (charset=...., etc)
     * @return map containing pairs <parameter name>, <parameter value>
     */
    const std::map<std::string, std::string> & parameters() const
    {
	return m_parameters;
    }

protected:
private:
    /// MIME Type (type/subtype)
    std::string m_mime_type;

    /// a list of content type paremeters
    std::map<std::string, std::string> m_parameters;
};

}
}
#endif