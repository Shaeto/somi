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
        m_uid = str;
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
        m_uid = str;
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
    m_syntaxes.reserve(syntaxes.size());
    std::copy(syntaxes.cbegin(), syntaxes.cend(), std::back_inserter(m_syntaxes));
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
    if (std::any_of(m_syntaxes.cbegin(),
            m_syntaxes.cend(),
            [&xfer_uid](const auto& x)
            {
                return x.enabled() && x.uid() == xfer_uid;
            }))
    {
        return true;
    }

    return false;
}

int TransferSyntaxArray::weight(const std::string& xfer_uid) const
{
    auto it = std::find_if(m_syntaxes.cbegin(),
        m_syntaxes.cend(),
        [&xfer_uid](const auto& x)
        {
            return x.enabled() && x.uid() == xfer_uid;
        });

    if (it != m_syntaxes.end())
    {
        return it - m_syntaxes.begin();
    }

    return -1;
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

std::list<E_TransferSyntax> SyntaxConfiguration::getEnabledXfers(std::string class_uid) const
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

std::list<std::string> SyntaxConfiguration::getEnabledUIDs(std::string class_uid) const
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