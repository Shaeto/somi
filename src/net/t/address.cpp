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
#include <somi/net/address.h>
#include <string>

class OFLogger;

extern OFLogger testLogger;

NSTEST(ADDRESS)
{
    // тестирование класса somi::net::Address и его окружения

    {
        somi::net::Address a("tcp://[::1]:21");
        NSCHECK(a.scheme().typeof() == somi::net::Scheme::Type::tcp);
        NSCHECK(a.host().typeof() == somi::net::Host::Type::ipv6);
        NSCHECK(a.port().defined());
        NSCHECK(a.path().typeof() == somi::net::Path::Type::unknown);
        NSCHECK(a.query().defined() == false);
        NSCHECK(a.host().tcp_hostname() == "::1");
        NSCHECK(a.port().tcp_port() == 21);
        NSCHECK(a.toString() == "tcp://[::1]:21");
    }
    {
        somi::net::Address a("file:");
        NSCHECK(a.host().typeof() == somi::net::Host::Type::unknown);
        NSCHECK(a.port().typeof() == somi::net::Port::Type::unknown);
        NSCHECK(a.path().typeof() == somi::net::Path::Type::unknown);
        NSCHECK(a.query().defined() == false);
        NSCHECK(a.toString() == "file:");
    }
    {
        somi::net::Address a("file:/semita/ianua");
        NSCHECK(a.host().typeof() == somi::net::Host::Type::unknown);
        NSCHECK(a.port().typeof() == somi::net::Port::Type::unknown);
        NSCHECK(a.path().typeof() == somi::net::Path::Type::defined);
        NSCHECK(a.query().defined() == false);
        NSCHECK(a.path().toString() == "/semita/ianua");
        NSCHECK(a.toString() == "file:/semita/ianua");
    }
    {
        somi::net::Address a("file:///semita/ianua");
        NSCHECK(a.toString() == "file:/semita/ianua");
        NSCHECK(a.path().toString() == "/semita/ianua");
    }
    {
        somi::net::Address a("file://www.novoscript.ru/semita/ianua");
        NSCHECK(a.toString() == "file://www.novoscript.ru/semita/ianua");
        NSCHECK(a.path().toString() == "/semita/ianua");
    }
    {
        somi::net::Address a("dicom://www.novoscript.ru/ae");
        NSCHECK(a.port().typeof() == somi::net::Port::Type::unknown);
        NSCHECK(a.toString() == "dicom://www.novoscript.ru/ae");
        NSCHECK(a.aetitle() == "ae");
        NSCHECK(a.path().toString() == "/ae");
    }
    {
        somi::net::Address a("dicoms://www.novoscript.ru:104/ae2");
        NSCHECK(a.scheme() == somi::net::Scheme("dicoms"));
        NSCHECK(a.host() == somi::net::Host{ "www.novoscript.ru" });
        NSCHECK(a.port() == 104);
        NSCHECK(a.aetitle() == "ae2");
        NSCHECK(a.path().toString() == "/ae2");
        NSCHECK(a.toString() == "dicoms://www.novoscript.ru:104/ae2");
    }
    {
        somi::net::Address a("hl7://www.novoscript.ru");
        NSCHECK(a.scheme() == somi::net::Scheme("hl7"));
        NSCHECK(a.host() == somi::net::Host{ "www.novoscript.ru" });
        NSCHECK(a.toString() == "hl7://www.novoscript.ru");
    }
    {
        somi::net::Address a("hl7://www.novoscript.ru:1177");
        NSCHECK(a.scheme() == somi::net::Scheme("hl7"));
        NSCHECK(a.host() == somi::net::Host{ "www.novoscript.ru" });
        NSCHECK(a.port() == 1177);
        NSCHECK(a.toString() == "hl7://www.novoscript.ru:1177");
    }
    {
        somi::net::Address a("https://www.novoscript.ru:8080/startup?go");
        NSCHECK(a.scheme() == somi::net::Scheme("https"));
        NSCHECK(a.host() == somi::net::Host{ "www.novoscript.ru" });
        NSCHECK(a.port() == 8080);
        NSCHECK(a.path().toString() == "/startup");
        NSCHECK(a.query().toString() == "go");
        NSCHECK(a.toString() == "https://www.novoscript.ru:8080/startup?go");
    }
    {
        somi::net::Address a1("dicoms://localhost:104/aetitle1");
        somi::net::Address a2("dicoms://localhost:104/aetitle2");
        somi::net::Address a3("dicoms://localhost:104/*");
        NSCHECK(!a1.matches(a2));
        NSCHECK(!a2.matches(a1));
        NSCHECK(a3.matches(a1));
        NSCHECK(a3.matches(a2));
        NSCHECK(a3.path().typeof() == somi::net::Path::Type::any);
    }
    {
        somi::net::Address a1("hl7://*:1079");
        somi::net::Address a2("hl7://[::]:1079");
        somi::net::Address a3("hl7://[::ffff:127.0.0.1]:1079");
        NSCHECK(a1.matches(a2));
        NSCHECK(a1.matches(a3));
    }
    {
        somi::net::Address a1("dicom://172.16.13.12/GEN1");
        somi::net::Address a2("dicom://[::ffff:172.16.13.12]/GEN1");
        NSCHECK(a1.matches(a2));
    }
    {
        somi::net::Address a1("unix://%2Fvar%2Frun%2Fsomi%2Fwebapi.sock/hello/world");
        NSCHECK(a1.defined());
        NSCHECK(a1.host().toString() == "/var/run/somi/webapi.sock");
        NSCHECK(a1.path().toString() == "/hello/world");
    }

    return 0;
}
