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

#ifndef NSSOMI_CRYPTO_PBKDF2_HMAC_STRING_H
#define NSSOMI_CRYPTO_PBKDF2_HMAC_STRING_H

#include <string>
#include <string_view>

namespace somi
{

namespace crypto
{

// класс поддержки вычисления PBKDF2
class PBKDF2_HMAC_String
{
public:
    /// default constructor
    PBKDF2_HMAC_String() : m_iterations(0)
    {
    }

    /// constructor, use provided key
    PBKDF2_HMAC_String(std::string_view key);

    /// constructs object and initialize it from provided string value and algorithm parameters
    PBKDF2_HMAC_String(std::string_view digest, unsigned int iterations, unsigned int key_length, std::string_view value);

    /// constructs object and initialize it from provided string value and algorithm parameters
    PBKDF2_HMAC_String(std::string_view digest,
        unsigned int iterations,
        unsigned int key_length,
        std::string_view salt,
        std::string_view value);

    /// форматировать ключ со всеми параметрами в виде строки
    operator std::string() const
    {
        return m_pbkdf2_key;
    }

    // получить ключ форматированный как текстовая строка
    // в виде "PBKDF2$<digest>$<iterations>$<salt>$<base64 encoded key>"
    const std::string& key() const
    {
        return m_pbkdf2_key;
    }

    // получить ключ виде последовательности байт
    const std::string& key_bytes() const
    {
        return m_key;
    }

    // получить ключ виде Base64
    std::string key_base64() const;

    // ключ пустой?
    bool empty() const
    {
        return m_iterations == 0;
    }

    // получить соль использованную при генерации ключа
    const std::string& get_salt() const
    {
        return m_salt;
    }

    // получить количество итераций функции использованных при генерации ключа
    unsigned int get_iterations() const
    {
        return m_iterations;
    }

    // получить длину ключа в виде количества байт
    unsigned int get_keylen() const
    {
        return static_cast<unsigned int>(m_key.size());
    }

    /// calculates a key from provided value and compares it with m_key
    bool operator==(std::string_view value) const;
    bool operator!=(std::string_view value) const;
private:
    unsigned int m_iterations;
    std::string m_digest;
    std::string m_salt;

    std::string m_key;
    std::string m_pbkdf2_key;

    static std::string make_key(std::string_view digest,
        unsigned int iterations,
        unsigned int key_length,
        std::string_view salt,
        std::string_view value);
};

}
}
#endif  // NSSOMI_CRYPTO_PBKDF2_HMAC_STRING_H