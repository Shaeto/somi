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

#include "lua_mod_crypto.h"

#include <somi/crypto/crchash.h>
#include <somi/utils/encode.h>
#include <somi/crypto/digest.h>
#include <somi/vendor.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/opensslv.h>
#include <openssl/types.h>
#include <stdlib.h>
#include <somi/scripting/module.h>
#include <cstring>
#include <exception>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

static int CRYPTO_tohex(lua_State* L);
static int CRYPTO_base32(lua_State* L);
static int CRYPTO_base64(lua_State* L);
static int CRYPTO_crc8(lua_State* L);
static int CRYPTO_crc16(lua_State* L);
static int CRYPTO_crc32(lua_State* L);
static int CRYPTO_digest(lua_State* L);
static int CRYPTO_encrypt(lua_State* L);
static int CRYPTO_decrypt(lua_State* L);
static int CRYPTO_bytestokey(lua_State* L);

namespace somi
{

namespace lua
{

ModuleCrypto::ModuleCrypto()
{
    m_class_methods = { { "tohex", CRYPTO_tohex },
        { "base32", CRYPTO_base32 },
        { "base64", CRYPTO_base64 },
        { "crc8", CRYPTO_crc8 },
        { "crc16", CRYPTO_crc16 },
        { "crc32", CRYPTO_crc32 },
        { "digest", CRYPTO_digest },
        { "encrypt", CRYPTO_encrypt },
        { "decrypt", CRYPTO_decrypt },
        { "bytestokey", CRYPTO_bytestokey } };
}

std::vector<std::string> ModuleCrypto::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Crypto" };
}

}
}

// crypto engine

static int CRYPTO_base64(lua_State* L)
{
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (value_len && value)
    {
        char* s = NULL;

        try
        {
            unsigned long b64len = Base64EncodeGetLength(value_len);
            s = reinterpret_cast<char*>(malloc(b64len + 1));
            b64len = Base64Encode(s, value, value_len);

            lua_pushlstring(L, s, b64len);

            free(s);
        }
        catch (std::exception& e)
        {
            if (s)
                free(s);
            luaL_error(L, "base64: %s", e.what());
        }

        return 1;
    }
    return 0;
}

static int CRYPTO_base32(lua_State* L)
{
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (value_len && value)
    {
        char* s = NULL;

        try
        {
            unsigned long b32len = Base32EncodeGetLength(value_len);
            s = reinterpret_cast<char*>(malloc(b32len + 1));
            b32len = Base32Encode(s, value, value_len);

            lua_pushlstring(L, s, b32len);

            free(s);
        }
        catch (std::exception& e)
        {
            if (s)
                free(s);
            luaL_error(L, "base32: %s", e.what());
        }

        return 1;
    }
    return 0;
}

static int CRYPTO_tohex(lua_State* L)
{
    static const char atohex[] = "0123456789abcdef";

    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (!value_len || !value)
        return 0;

    std::vector<char> s(value_len * 2);
    for (size_t i = 0; i < value_len; i++)
    {
        s[i * 2] = atohex[(value[i] >> 4) & 15];
        s[i * 2 + 1] = atohex[value[i] & 15];
    }

    lua_pushlstring(L, s.data(), value_len * 2);
    return 1;
}

static int CRYPTO_crc8(lua_State* L)
{
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (value_len && value)
    {
        CRC08Hash crc;

        crc.Reset();
        crc.Update(value, value_len);

        lua_pushnumber(L, crc.Evaluate());

        return 1;
    }
    return 0;
}

static int CRYPTO_crc16(lua_State* L)
{
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (value_len && value)
    {
        CRC16Hash crc;

        crc.Reset();
        crc.Update(value, value_len);

        lua_pushnumber(L, crc.Evaluate());

        return 1;
    }
    return 0;
}

static int CRYPTO_crc32(lua_State* L)
{
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 1, &value_len);

    if (value_len && value)
    {
        CRC32Hash crc;

        crc.Reset();
        crc.Update(value, value_len);

        lua_pushnumber(L, crc.Evaluate());

        return 1;
    }
    return 0;
}

static int CRYPTO_digest(lua_State* L)
{
    size_t value_len = 0;

    const char* digest = luaL_checkstring(L, 1);
    const char* value = lua_tolstring(L, 2, &value_len);

    if (std::strcmp(digest, "XXH64") == 0)
    {
        somi::crypto::DigestXXH64 d;
        d.update(value, value_len);
        std::vector<unsigned char> r = d.final();
        lua_pushlstring(L, reinterpret_cast<const char*>(r.data()), r.size());
        return 1;
    }
    if (std::strcmp(digest, "XXH128") == 0)
    {
        somi::crypto::DigestXXH128 d;
        d.update(value, value_len);
        std::vector<unsigned char> r = d.final();
        lua_pushlstring(L, reinterpret_cast<const char*>(r.data()), r.size());
        return 1;
    }

    const EVP_MD* d = EVP_get_digestbyname(digest);

    if (!d)
    {
        luaL_error(L, "Failed to recognize cipher %s", digest);
    }

    if (value_len && value)
    {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
        EVP_MD_CTX* evp = EVP_MD_CTX_create();
#else
        EVP_MD_CTX* evp = EVP_MD_CTX_new();
#endif
        EVP_MD_CTX_init(evp);

        EVP_DigestInit_ex(evp, d, NULL);
        EVP_DigestUpdate(evp, value, value_len);

        unsigned char md_value[EVP_MAX_MD_SIZE];
        unsigned int md_len;

        EVP_DigestFinal_ex(evp, md_value, &md_len);

#if OPENSSL_VERSION_NUMBER < 0x10100000L
        EVP_MD_CTX_destroy(evp);
#else
        EVP_MD_CTX_free(evp);
#endif
        lua_pushlstring(L, reinterpret_cast<const char*>(md_value), md_len);

        return 1;
    }
    return 0;
}

static int CRYPTO_encrypt(lua_State* L)
{
    size_t value_len = 0, key_len = 0, iv_len = 0;

    int argc = lua_gettop(L);

    const char* cipher = lua_tostring(L, 1);
    const char* value = lua_tolstring(L, 2, &value_len);
    const char* key = NULL;
    const char* iv = NULL;

    const EVP_CIPHER* c;

    c = EVP_get_cipherbyname(cipher);

    if (!c)
    {
        luaL_error(L, "Failed to recognize cipher %s", cipher);
    }

    std::vector<unsigned char> keydata;

    if (argc > 3)
    {
        key = lua_tolstring(L, 3, &key_len);
        iv = lua_tolstring(L, 4, &iv_len);
    }
    else
    {
        // generate keys from password
        size_t psw_len = 0;
        const char* psw = lua_tolstring(L, 3, &psw_len);
        keydata.resize(static_cast<size_t>(EVP_CIPHER_key_length(c) + EVP_CIPHER_iv_length(c)));
        PKCS5_PBKDF2_HMAC_SHA1(psw, static_cast<int>(psw_len), NULL, 0, 1000, static_cast<int>(keydata.size()), &keydata[0]);
        key = reinterpret_cast<const char*>(&keydata[0]);
        key_len = static_cast<size_t>(EVP_CIPHER_key_length(c));
        iv = reinterpret_cast<const char*>(&keydata[key_len]);
        iv_len = static_cast<size_t>(EVP_CIPHER_iv_length(c));
    }

    if (value_len && value)
    {
        int out_len = 0, tmplen = 0;

        EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();

        EVP_CIPHER_CTX_init(ctx);

        if (!EVP_EncryptInit_ex(
                ctx, c, NULL, reinterpret_cast<const unsigned char*>(key), reinterpret_cast<const unsigned char*>(iv)))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "EncryptInit for %s failed: %s", cipher, emsg);
        }

        //        EVP_CIPHER_CTX_set_padding(&ctx, 0);

        std::vector<unsigned char> out_value;

        out_value.resize(value_len + static_cast<size_t>(EVP_CIPHER_block_size(c)) + 1);

        if (!EVP_EncryptUpdate(
                ctx, &out_value[0], &out_len, reinterpret_cast<const unsigned char*>(value), static_cast<int>(value_len)))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "Encrypt %s failed: %s", cipher, emsg);
        }

        if (!EVP_EncryptFinal_ex(ctx, &out_value[static_cast<size_t>(out_len)], &tmplen))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "EncryptFinal for %s failed: %s", cipher, emsg);
        }

        out_len += tmplen;

        EVP_CIPHER_CTX_free(ctx);

        lua_pushlstring(L, reinterpret_cast<const char*>(&out_value[0]), static_cast<size_t>(out_len));

        return 1;
    }
    return 0;
}

static int CRYPTO_decrypt(lua_State* L)
{
    size_t value_len = 0, key_len = 0, iv_len = 0;

    int argc = lua_gettop(L);

    const char* cipher = lua_tostring(L, 1);
    const char* value = lua_tolstring(L, 2, &value_len);
    const char* key = NULL;
    const char* iv = NULL;

    const EVP_CIPHER* c;

    c = EVP_get_cipherbyname(cipher);

    if (!c)
    {
        luaL_error(L, "Failed to recognize cipher %s", cipher);
    }

    std::vector<unsigned char> keydata;

    if (argc > 3)
    {
        key = lua_tolstring(L, 3, &key_len);
        iv = lua_tolstring(L, 4, &iv_len);
    }
    else
    {
        // generate keys from password
        size_t psw_len = 0;
        const char* psw = lua_tolstring(L, 3, &psw_len);
        keydata.resize(static_cast<size_t>(EVP_CIPHER_key_length(c) + EVP_CIPHER_iv_length(c)));
        PKCS5_PBKDF2_HMAC_SHA1(psw, static_cast<int>(psw_len), NULL, 0, 1000, static_cast<int>(keydata.size()), &keydata[0]);
        key = reinterpret_cast<const char*>(&keydata[0]);
        key_len = static_cast<size_t>(EVP_CIPHER_key_length(c));
        iv = reinterpret_cast<const char*>(&keydata[key_len]);
        iv_len = static_cast<size_t>(EVP_CIPHER_iv_length(c));
    }

    if (value_len && value)
    {
        int out_len = 0, tmplen = 0;

        EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();

        EVP_CIPHER_CTX_init(ctx);

        if (!EVP_DecryptInit_ex(
                ctx, c, NULL, reinterpret_cast<const unsigned char*>(key), reinterpret_cast<const unsigned char*>(iv)))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "DecryptInit for %s failed: %s", cipher, emsg);
        }

        //        EVP_CIPHER_CTX_set_padding(&ctx, 0);

        std::vector<unsigned char> out_value;

        out_value.resize(value_len + static_cast<size_t>(EVP_CIPHER_block_size(c)) + 1);

        if (!EVP_DecryptUpdate(
                ctx, &out_value[0], &out_len, reinterpret_cast<const unsigned char*>(value), static_cast<int>(value_len)))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "Decrypt %s failed: %s", cipher, emsg);
        }

        if (!EVP_DecryptFinal_ex(ctx, &out_value[static_cast<size_t>(out_len)], &tmplen))
        {
            char emsg[1024] = { 0 };
            ERR_error_string_n(ERR_get_error(), emsg, sizeof(emsg) - 1);
            emsg[sizeof(emsg) - 1] = 0;
            luaL_error(L, "EncryptFinal for %s failed: %s", cipher, emsg);
        }

        if (tmplen > 0)
            out_len += tmplen;

        EVP_CIPHER_CTX_free(ctx);

        lua_pushlstring(L, reinterpret_cast<const char*>(&out_value[0]), static_cast<size_t>(out_len));

        return 1;
    }
    return 0;
}

static int CRYPTO_bytestokey(lua_State* L)
{
    size_t value_len = 0;

    const char* cipher = lua_tostring(L, 1);
    const char* value = lua_tolstring(L, 2, &value_len);

    const EVP_CIPHER* c;

    c = EVP_get_cipherbyname(cipher);

    if (!c)
    {
        luaL_error(L, "Failed to recognize cipher %s", cipher);
    }

    std::vector<unsigned char> keydata;

    // generate keys from password
    keydata.resize(static_cast<size_t>(EVP_CIPHER_key_length(c) + EVP_CIPHER_iv_length(c)));
    PKCS5_PBKDF2_HMAC_SHA1(value, static_cast<int>(value_len), NULL, 0, 1000, static_cast<int>(keydata.size()), &keydata[0]);
    const char* key = reinterpret_cast<const char*>(&keydata[0]);
    int key_len = EVP_CIPHER_key_length(c);
    const char* iv = reinterpret_cast<const char*>(&keydata[static_cast<size_t>(key_len)]);
    int iv_len = EVP_CIPHER_iv_length(c);

    lua_pushlstring(L, key, static_cast<size_t>(key_len));

    lua_pushlstring(L, iv, static_cast<size_t>(iv_len));

    return 2;
}
