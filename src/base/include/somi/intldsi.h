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

#ifndef NSSOMI_SOMI_INTL_DSI_H
#define NSSOMI_SOMI_INTL_DSI_H

#include <somi/dsi.h>

namespace somi
{

namespace intl
{

class SpecificCharacterSetWorker;

namespace dsi
{

/// provides conversion of dicom fields to UTF8
class node : public somi::dsi::node
{
public:
    node();
    node(const somi::dsi::node& that);
    node(somi::dsi::node&& that);
    node(node&& that);

    ~node() override;

    using somi::dsi::node::find;
    bool find(std::string_view name, std::string& value, std::string_view def = std::string_view{}) const override;

    using somi::dsi::node::getString;

    bool getString(const somi::dsi::tag_item* item, std::string& value, int pos = -1, char delim = '\\') const override;
    bool getStrings(const somi::dsi::tag_item* item,
        std::vector<std::string>& values,
        char delim = '\\',
        bool trimSpaces = false) const override;

    /* recognize character set and initialize conversion engine
     * @param force_conversion - input, boolean, force conversion for UTF8 source data
     * @param flags - input, unsigned int, set flags controlling converter behavior, see OFCharacterEncoding::setConversionFlags
     */
    const node& initCS(bool force_conversion = false, unsigned int flags = 0);

protected:
private:
    std::unique_ptr<somi::intl::SpecificCharacterSetWorker> m_enc;
};

}
}
}
#endif
