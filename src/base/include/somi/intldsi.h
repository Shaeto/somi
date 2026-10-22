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
    node() noexcept : node(somi::dsi::item_type_t::MAP)
    {
    }

    node(somi::dsi::item_type_t item_type) noexcept;
    node(const somi::dsi::node& that) noexcept;
    node(somi::dsi::node&& that) noexcept;
    node(node&& that) noexcept;

    ~node() override;

    using somi::dsi::node::find;
    bool find(std::string_view name, std::string& value, std::string_view def = std::string_view{}) const override;

    using somi::dsi::node::getString;

    bool getString(const somi::dsi::tag_item* item, std::string& value, int pos = -1) const override;
    bool getStrings(const somi::dsi::tag_item* item, std::vector<std::string>& values, bool trimSpaces = false) const override;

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
