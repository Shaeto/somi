use Test::More tests => 10;

BEGIN { use_ok('SOMI::Utils::DateTime') }

ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('2019-12-11 21:01:40.986381+03') == 1576087300986);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('2019-12-11 21:01:40.986381+03:00') == 1576087300986);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('20191211T210140.986381+0300') == 1576087300986);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('20191211T210140.986381+03') == 1576087300986);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('2019-12-11 21:01:40+03') == 1576087300000);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('20191211T210140+0300') == 1576087300000);

ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('PT1M/20191211T210140+0300') == (1576087300000 - 60000));
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('P1MT2H/20191211T210140.123+0300') == 1573488100123);
ok(SOMI::Utils::DateTime::parse_datetime_iso8601_ms('20191211T210140.123+0300/P1Y1M1WT2H1M1S') == 1610827361123);
