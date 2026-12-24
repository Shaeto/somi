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

#include <somi/dicom/syntax.h>
#include <somi/dicom/uid/code.h>
#include <stdexcept>
#include <algorithm>
#include <exception>
#include <iterator>
#include <utility>

namespace somi
{

namespace dicom
{

AbstractSyntax::AbstractSyntax(std::string str)
{
    if (str.length() == 0)
        throw std::invalid_argument("empty UID");

    if (str[0] == '_')
    {
        // disabled syntax

        if (str.length() == 1)
            throw std::invalid_argument("empty UID");

        m_uid = str.substr(1);
        m_enabled = false;
    }
    else
    {
        m_uid = std::move(str);
        m_enabled = true;
    }

    // проверяем а не похоже ли на короткий код ?
    if (m_uid.length() < 4)
    {
        if (!somi::dicom::CodeToUid(m_uid, m_uid))
        {
            throw std::invalid_argument("invalid UID short code \"" + m_uid + "\"");
        }
    }
}

std::string AbstractSyntax::to_string(bool use_code) const
{
    if (use_code)
    {
        std::string code;

        if (somi::dicom::UidToCode(m_uid, code))
        {
            if (!m_enabled)
                return "_" + code;

            return code;
        }
        // если короткого кода не нашлось то используем полную форму
    }

    if (!m_enabled)
        return "_" + m_uid;

    return m_uid;
}

TransferSyntax::TransferSyntax(std::string str)
{
    if (str.length() == 0)
        throw std::invalid_argument("empty UID");

    if (str[0] == '_')
    {
        // disabled syntax

        if (str.length() == 1)
            throw std::invalid_argument("empty UID");

        m_uid = str.substr(1);
        m_enabled = false;
    }
    else
    {
        m_uid = std::move(str);
        m_enabled = true;
    }

    // проверяем а не похоже ли на короткий код ?
    if (m_uid.length() < 4)
    {
        if (!somi::dicom::CodeToUid(m_uid, m_uid))
        {
            throw std::invalid_argument("invalid UID short code \"" + m_uid + "\"");
        }
    }

    m_xferSyn = DcmXfer(m_uid.c_str()).getXfer();
}

std::string TransferSyntax::to_string(bool use_code) const
{
    if (use_code)
    {
        std::string code;

        if (somi::dicom::UidToCode(m_uid, code))
        {
            if (!m_enabled)
                return "_" + code;

            return code;
        }
        // если короткого кода не нашлось то используем полную форму
    }

    if (!m_enabled)
        return "_" + m_uid;

    return m_uid;
}

TransferSyntaxArray::TransferSyntaxArray(const std::vector<std::string>& syntaxes)
{
    m_syntaxes.assign(syntaxes.cbegin(), syntaxes.cend());
    for (size_t i = m_syntaxes.size(); i > 0; --i)
    {
        m_weights[m_syntaxes[i - 1].uid()] = i - 1;
    }
}

std::list<E_TransferSyntax> TransferSyntaxArray::getEnabledXfers() const
{
    std::list<E_TransferSyntax> list;

    for (const auto& x : m_syntaxes)
    {
        if (x.enabled())
            list.push_back(x.xferSyn());
    }

    return list;
}

std::list<std::string> TransferSyntaxArray::getEnabledUIDs() const
{
    std::list<std::string> list;

    for (const auto& x : m_syntaxes)
    {
        if (x.enabled())
            list.push_back(x.uid());
    }

    return list;
}

bool TransferSyntaxArray::supported(const std::string& xfer_uid) const
{
    const auto it = m_weights.find(xfer_uid);
    if (it == m_weights.end())
        return false;
    return m_syntaxes[it->second].enabled();
}

bool TransferSyntaxArray::disabled(const std::string& xfer_uid) const
{
    const auto it = m_weights.find(xfer_uid);
    if (it == m_weights.end())
        return false;
    return !m_syntaxes[it->second].enabled();
}

bool TransferSyntaxArray::known(const std::string& xfer_uid) const
{
    return m_weights.contains(xfer_uid);
}

int TransferSyntaxArray::weight(const std::string& xfer_uid) const
{
    const auto it = m_weights.find(xfer_uid);
    if (it == m_weights.end() || !m_syntaxes[it->second].enabled())
        return -1;

    return static_cast<int>(it->second);
}

SyntaxConfiguration::SyntaxConfiguration(std::unordered_map<AbstractSyntax, TransferSyntaxArray> conf) : m_conf(conf)
{
}

void SyntaxConfiguration::add(AbstractSyntax abstract_syntax, TransferSyntaxArray xfer_syntaxes)
{
    m_conf.emplace(abstract_syntax, xfer_syntaxes);
}

bool SyntaxConfiguration::supported(const std::string& class_uid) const
{
    try
    {
        const auto& it = conf().find(class_uid);
        return it != conf().end() && it->first.enabled();
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool SyntaxConfiguration::disabled(const std::string& class_uid) const
{
    try
    {
        const auto& it = conf().find(class_uid);
        if (it == conf().end())
            return false;
        return !it->first.enabled();
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool SyntaxConfiguration::known(const std::string& class_uid) const
{
    return conf().contains(class_uid);
}

bool SyntaxConfiguration::supported(const std::string& class_uid, const std::string& xfer_uid) const
{
    try
    {
        const auto& it = conf().find(class_uid);
        if (it == conf().end() || !it->first.enabled())
            return false;
        return it->second.supported(xfer_uid);
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool SyntaxConfiguration::disabled(const std::string& class_uid, const std::string& xfer_uid) const
{
    try
    {
        const auto& it = conf().find(class_uid);
        if (it == conf().end())
            return false;
        if (!it->first.enabled())
            return true;
        return !it->second.supported(xfer_uid);
    }
    catch (const std::exception& e)
    {
    }
    return false;
}

bool SyntaxConfiguration::known(const std::string& class_uid, const std::string& xfer_uid) const
{
    const auto it = conf().find(class_uid);
    if (it == conf().end())
        return false;
    return it->second.known(xfer_uid);
}

std::list<E_TransferSyntax> SyntaxConfiguration::getEnabledXfers(const std::string& class_uid) const
{
    //    std::list<E_TransferSyntax> list;

    try
    {
        const auto& it = conf().find(class_uid);
        if (it == conf().end() || !it->first.enabled())
            return {};
        return it->second.getEnabledXfers();
    }
    catch (const std::exception& e)
    {
    }
    return {};
}

std::list<std::string> SyntaxConfiguration::getEnabledUIDs(const std::string& class_uid) const
{
    try
    {
        const auto& it = conf().find(class_uid);
        if (it == conf().end() || !it->first.enabled())
            return {};
        return it->second.getEnabledUIDs();
    }
    catch (const std::exception& e)
    {
    }
    return {};
}

}
}