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

#ifdef __cplusplus
extern "C"
{
#endif

#include "EXTERN.h"
#include "perl.h"
#include "XSUB.h"

#ifdef __cplusplus
}
#endif

#include "somi/crypto/hashes.h"
#include "somi/crypto/xxhash/xxhash.h"

/* Formats */
#define F_BIN 0
#define F_HEX 1

MODULE = SOMI::Hash    PACKAGE = SOMI::Hash

U32
SuperFastHash(s)
PREINIT:
    const char *data = NULL;
    STRLEN len = 0;
CODE:
    data = SvPV(ST(0), len);
    RETVAL = SuperFastHash(data, len);
OUTPUT:
    RETVAL

void
xxHash64(...)
    ALIAS:
        SOMI::Hash::xxHash64        = F_BIN
        SOMI::Hash::xxHash64_hex    = F_HEX

    PREINIT:
        XXH64_state_t *state;
        int i;
        unsigned char *data;
        STRLEN len;
        XXH64_hash_t hash;
        char str_hash[17]; /* 16 hexa characters + terminating zero */
        const char digits[] = "0123456789ABCDEF";
    PPCODE:
        state = XXH64_createState();
        XXH64_reset(state, 0);
        for (i = 0; i < items; i++) {
            data = (unsigned char *)(SvPVbyte(ST(i), len));
            XXH64_update(state, data, len);
        }
        hash = XXH64_digest(state);
        XXH64_freeState(state);

        if (ix == F_BIN) {
            for(i=0; i<8; i++)
                str_hash[7 - i] = (hash >> (i*8)) & 255;
            str_hash[8] = 0;
        } else if (ix == F_HEX) {
            for(i=0; i<16; i++)
                str_hash[15 - i] = digits[(hash >> (i*4)) & 15];
            str_hash[16] = 0;
        } else {
            croak("Bad conversion type (%d)", ix);
        }

        XPUSHs(sv_2mortal(newSVpv(str_hash, 0)));
        XSRETURN(1);

void
xxHash128(...)
    ALIAS:
        SOMI::Hash::xxHash128        = F_BIN
        SOMI::Hash::xxHash128_hex    = F_HEX

    PREINIT:
        XXH3_state_t *state;
        int i;
        unsigned char *data;
        STRLEN len;
        XXH128_hash_t hash;
        char str_hash[33]; /* 32 hexa characters + terminating zero */
        const char digits[] = "0123456789ABCDEF";
    PPCODE:
        state = XXH3_createState();
        XXH3_128bits_reset(state);
        for (i = 0; i < items; i++) {
            data = (unsigned char *)(SvPVbyte(ST(i), len));
            XXH3_128bits_update(state, data, len);
        }
        hash = XXH3_128bits_digest(state);
        XXH3_freeState(state);

        if (ix == F_BIN) {
            for(i=0; i<8; i++) {
                str_hash[7 - i] = (hash.high64 >> (i*8)) & 255;
                str_hash[15 - i] = (hash.low64 >> (i*8)) & 255;
            }
            str_hash[16] = 0;
        } else if (ix == F_HEX) {
            for(i=0; i<16; i++) {
                str_hash[15 - i] = digits[(hash.high64 >> (i*4)) & 15];
                str_hash[31 - i] = digits[(hash.low64 >> (i*4)) & 15];
            }
            str_hash[32] = 0;
        } else {
            croak("Bad conversion type (%d)", ix);
        }

        XPUSHs(sv_2mortal(newSVpv(str_hash, 0)));
        XSRETURN(1);