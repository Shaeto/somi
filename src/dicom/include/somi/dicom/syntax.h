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

#ifndef NSSOMI_DICOM_SYNTAX_H
#define NSSOMI_DICOM_SYNTAX_H

#include <dcmtk/dcmdata/dcxfer.h>
#include <string>
#include <list>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <cstddef>
#include <string_view>

namespace somi
{

namespace dicom
{

class AbstractSyntax
{
public:
    AbstractSyntax(std::string str);

    /// получить UID класса
    inline const std::string& uid() const
    {
        return m_uid;
    }

    /// синтакс разрешен ?
    inline bool enabled() const
    {
        return m_enabled;
    }

    /// оператор сравнения
    inline bool operator==(const AbstractSyntax& b) const
    {
        return m_uid == b.m_uid;
    }

    /// метод отображения класса в строку
    std::string to_string(bool use_code) const;

protected:
private:
    /// DICOM Abstract Syntax UID
    std::string m_uid;

    /// флаг включен/выключен
    bool m_enabled;
};

}
}

template<>
struct std::hash<somi::dicom::AbstractSyntax>
{
    auto operator()(const somi::dicom::AbstractSyntax& b) const -> size_t
    {
        return std::hash<std::string>()(b.uid());
    }
};

namespace somi
{

namespace dicom
{

class TransferSyntax
{
public:
    // parse Transfer Syntax from string
    // allowed string format is <uid> for <_uid>
    TransferSyntax(std::string str);

    inline const std::string& uid() const
    {
        return m_uid;
    }

    inline E_TransferSyntax xferSyn() const
    {
        return m_xferSyn;
    }

    inline bool enabled() const
    {
        return m_enabled;
    }

    std::string to_string(bool use_code) const;

protected:
private:
    /// Transfer syntax is enabled
    bool m_enabled;
    /// Transfer syntax UID
    std::string m_uid;
    /// transfer syntax enum
    E_TransferSyntax m_xferSyn;
};

class TransferSyntaxArray
{
public:
    TransferSyntaxArray(const std::vector<std::string>& syntaxes);

    const std::vector<TransferSyntax>& syntaxes() const
    {
        return m_syntaxes;
    }

    void add(TransferSyntax xfer)
    {
        m_syntaxes.emplace_back(xfer);
    }

    std::list<E_TransferSyntax> getEnabledXfers() const;

    std::list<std::string> getEnabledUIDs() const;

    bool supported(const std::string& xfer_uid) const;

    // вычисление веса синтаксиса, чем меньше тем приоритет выше
    // < 0 если синтаксиса нет в списке либо он выключен
    int weight(const std::string& xfer_uid) const;
protected:
private:
    std::vector<TransferSyntax> m_syntaxes;
};

class SyntaxConfiguration
{
public:
    SyntaxConfiguration()
    {
    }

    SyntaxConfiguration(std::unordered_map<AbstractSyntax, TransferSyntaxArray> conf);

    const std::unordered_map<AbstractSyntax, TransferSyntaxArray>& conf() const
    {
        return m_conf;
    }

    /// добавить новый класс и его синтаксисы передачи данных
    void add(AbstractSyntax abstract_syntax, TransferSyntaxArray xfer_syntaxes);

    /// проверка поддерживает ли конфигурация указанный DICOM класс
    bool supported(const std::string& class_uid) const;

    /// проверка поддерживает ли конфигурация указанные DICOM класс и синтаксис передачи данных
    bool supported(const std::string& class_uid, const std::string& xfer_uid) const;

    /// очистить конфигурацию
    void clear()
    {
        m_conf.clear();
    }

    std::list<E_TransferSyntax> getEnabledXfers(std::string class_uid) const;

    std::list<std::string> getEnabledUIDs(std::string class_uid) const;

protected:
private:
    std::unordered_map<AbstractSyntax, TransferSyntaxArray> m_conf;
};

}
}
#endif  // NSSOMI_DICOM_SYNTAX_H