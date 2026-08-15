use Test::More tests => 14;
BEGIN { use_ok('SOMI::Logs::Parser') };

sub _match3 {
    return 0 unless scalar(@_) == 6;

    for (my $i = 0; $i < 3; $i++) {
      if ($_[$i] ne $_[$i+3]) {
        diag("$i, $_[$i] ne $_[$i+3]");
        return 0;
      }
    }
    return 1;
}

use POSIX qw(tzset mktime strftime);

my $l = SOMI::Logs::Parser->new();
ok($l);

$ENV{TZ} = 'Europe/Moscow'; 
tzset();

ok(_match3($l->ParseTimestamp(\'2017-04-27 23:40:10, Hello World!'), 1493325610000, 0, 19));
ok(_match3($l->ParseTimestamp(\'2017-04-27 23:40:10.665, Hello World!'), 1493325610665, 0, 23));

ok(_match3($l->ParseTimestamp(\'Hello World ! [2017-04-27 23:40:10], Hello World!'), 1493325610000, 14, 21));
ok(_match3($l->ParseTimestamp(\'[2017-04-27 23:40:10.665], Hello World!'), 1493325610665, 0, 25));

$ENV{TZ} = 'America/Los_Angeles';

tzset();

# before DST (Winter time)

ok(_match3($l->ParseTimestamp(\'2017-02-27 23:40:10, Hello World!'), 1488267610000, 0, 19));
ok(_match3($l->ParseTimestamp(\'2017-02-27 23:40:10.665, Hello World!'), 1488267610665, 0, 23));

ok(_match3($l->ParseTimestamp(\'Hello World ! [2017-02-27 23:40:10], Hello World!'), 1488267610000, 14, 21));
ok(_match3($l->ParseTimestamp(\'[2017-02-27 23:40:10.665], Hello World!'), 1488267610665, 0, 25));

# after DST (Summer time)

ok(_match3($l->ParseTimestamp(\'2017-04-27 23:40:10, Hello World!'), 1493361610000, 0, 19));
ok(_match3($l->ParseTimestamp(\'2017-04-27 23:40:10.665, Hello World!'), 1493361610665, 0, 23));

ok(_match3($l->ParseTimestamp(\'Hello World ! [2017-04-27 23:40:10], Hello World!'), 1493361610000, 14, 21));
ok(_match3($l->ParseTimestamp(\'[2017-04-27 23:40:10.665], Hello World!'), 1493361610665, 0, 25));
