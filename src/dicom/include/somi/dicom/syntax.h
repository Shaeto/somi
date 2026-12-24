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

    // да если известен и не выключен
    bool supported(const std::string& xfer_uid) const;

    // да если известен и выключен
    bool disabled(const std::string& xfer_uid) const;

    // да если известен
    bool known(const std::string& xfer_uid) const;

    // вычисление веса синтаксиса, чем меньше тем приоритет выше
    // < 0 если синтаксиса нет в списке либо он выключен
    int weight(const std::string& xfer_uid) const;

protected:
private:
    std::vector<TransferSyntax> m_syntaxes;
    std::unordered_map<std::string, size_t> m_weights;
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
    /// то есть он есть в списке и он не отключен
    bool supported(const std::string& class_uid) const;

    /// проверка выключен ли в конфигурации указанный DICOM класс
    bool disabled(const std::string& class_uid) const;

    /// проверка известен ли в конфигурации указанный DICOM класс
    bool known(const std::string& class_uid) const;

    /// проверка поддерживает ли конфигурация указанные DICOM класс и синтаксис передачи данных
    /// то есть они оба есть в списке и они не отключены
    bool supported(const std::string& class_uid, const std::string& xfer_uid) const;

    /// проверка выключен ли в конфигурации указанный DICOM класс и синтаксис передачи данных
    bool disabled(const std::string& class_uid, const std::string& xfer_uid) const;

    /// проверка известна ли в конфигурации пара класс/синтаксис
    bool known(const std::string& class_uid, const std::string& xfer_uid) const;

    /// очистить конфигурацию
    void clear()
    {
        m_conf.clear();
    }

    std::list<E_TransferSyntax> getEnabledXfers(const std::string& class_uid) const;

    std::list<std::string> getEnabledUIDs(const std::string& class_uid) const;

protected:
private:
    std::unordered_map<AbstractSyntax, TransferSyntaxArray> m_conf;
};

}
}
#endif  // NSSOMI_DICOM_SYNTAX_H