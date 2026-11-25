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
#include <somi/auth/access.h>
#include <list>
#include <string>
#include <string_view>
#include <vector>

using namespace std::literals;

NSTEST(auth_access_scopeA)
{
    somi::access::Scope scopeR("somi"), scopeC("somi:test.read");

    NSCHECK(scopeR.path() == ((std::vector<std::string>){ "somi" }));
    NSCHECK(scopeR.permission() == somi::access::Permission::Empty);

    NSCHECK(scopeC.path() == ((std::vector<std::string>){ "somi", "test" }));
    NSCHECK(scopeC.permission() == somi::access::Permission::Read);

    NSCHECK(scopeR.contains(scopeC));
    NSCHECK(!scopeC.contains(scopeR));

    NSCHECK(!scopeR.has(scopeC));
    NSCHECK(scopeC.has(scopeR));

    NSCHECK(scopeR.allows(somi::access::Permission::Read, scopeC));
    NSCHECK(!scopeR.allows(somi::access::Permission::Write, scopeC));
    NSCHECK(!scopeC.allows(somi::access::Permission::Read, scopeR));

    return 0;
}

NSTEST(auth_access_scopeB)
{
    somi::access::Credential credential(true,
        "tester",
        "00000000-0000-4000-8000-000000000001",
        "somi.testing",
        "client",
        (std::list<std::string>){ "somi:test.read" });
    credential.set_auth_name("tester");
    credential.set_access_token("0123456789", 1, 60);

    NSCHECK(credential.get_client_id() == "tester");
    NSCHECK(credential.get_auth_id() == "somi.testing");
    NSCHECK(credential.get_auth_role() == "client");
    NSCHECK(credential.get_auth_name() == "tester");
    NSCHECK(credential.get_access_token() == "0123456789");
    NSCHECK(credential.get_access_token_issued_at() == 1);
    NSCHECK(credential.get_access_token_expires_in() == 60);

    NSCHECK(credential.scopes().list().front().path() == ((std::vector<std::string>){ "somi", "test" }));
    NSCHECK(credential.scopes().list().front().permission() == somi::access::Permission::Read);

    NSCHECK(!credential.containsScope("somi"sv));
    NSCHECK(credential.containsScope("somi:test"sv));
    NSCHECK(!credential.containsScope("somi:testt"sv));
    NSCHECK(!credential.containsScope("somi:tes"sv));
    NSCHECK(credential.containsScope("somi:test:go"sv));

    NSCHECK(credential.hasScope("somi"sv));
    NSCHECK(credential.hasScope("somi:test"sv));
    NSCHECK(!credential.hasScope("somi:testt"sv));
    NSCHECK(!credential.hasScope("somi:tes"sv));
    NSCHECK(!credential.hasScope("somi:test:go"sv));

    NSCHECK(!credential.hasAccess("somi"sv, somi::access::Permission::Read));
    NSCHECK(credential.hasAccess("somi:test"sv, somi::access::Permission::Read));
    NSCHECK(!credential.hasAccess("somi:tes"sv, somi::access::Permission::Read));
    NSCHECK(!credential.hasAccess("somi:testt"sv, somi::access::Permission::Read));
    NSCHECK(!credential.hasAccess("somi:test"sv, somi::access::Permission::Write));
    NSCHECK(credential.hasAccess("somi:test:go"sv, somi::access::Permission::Read));
    NSCHECK(!credential.hasAccess("somi:test2:go"sv, somi::access::Permission::Read));

    return 0;
}
