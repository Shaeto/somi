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

#include <somi/tests/test.h>
#include <somi/crypto/hmac.h>
#include <string>

NSTEST(HMAC)
{
    NSCHECK(somi::crypto::HmacSHA1("World Hello!", "Hello World!").digest() == "d3871c0d58e2bdb26386354a44f14ef9d363a57e");
    NSCHECK(somi::crypto::HmacSHA1("World Hello!", "Hello World!").digest_base64() == "04ccDVjivbJjhjVKRPFO+dNjpX4=");

    NSCHECK(somi::crypto::HmacSHA256("World Hello!", "Hello World!").digest()
        == "646efefbc3fa5b281c51cb237d65338e805c444c27e04d8455a9998b029a77a3");
    NSCHECK(somi::crypto::HmacSHA256("World Hello!", "Hello World!").digest_base64()
        == "ZG7++8P6WygcUcsjfWUzjoBcREwn4E2EVamZiwKad6M=");

    NSCHECK(somi::crypto::HmacSHA384("World Hello!", "Hello World!").digest()
        == "8f7451714e3fe5e8917454a738f7bf1a6d436742f73aaf9a72c9549dcf2525a1b3125ab0ac923bb25178825fe3baf343");
    NSCHECK(somi::crypto::HmacSHA384("World Hello!", "Hello World!").digest_base64()
        == "j3RRcU4/5eiRdFSnOPe/Gm1DZ0L3Oq+acslUnc8lJaGzElqwrJI7slF4gl/juvND");

    NSCHECK(somi::crypto::HmacSHA512("World Hello!", "Hello World!").digest()
        == "83d175261977d7f0f6c1883170eaa8a2411c2b772c77d6aa83c345cdf8d205c0edd0ca1d5d93d5177374376681f91913533de171a0671e929678ccb86b614e15");
    NSCHECK(somi::crypto::HmacSHA512("World Hello!", "Hello World!").digest_base64()
        == "g9F1Jhl31/D2wYgxcOqookEcK3csd9aqg8NFzfjSBcDt0ModXZPVF3N0N2aB+RkTUz3hcaBnHpKWeMy4a2FOFQ==");

    return 0;
}
