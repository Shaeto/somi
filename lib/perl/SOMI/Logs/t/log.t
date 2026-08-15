use strict;
use warnings;

use Test::More;
use Data::Dumper;

my $tests => 0;

BEGIN { use_ok('SOMI::Logs::History'); }

my $h = SOMI::Logs::History->new({ });
ok($h);

my $a = $h->messages({ zone => 'cid' });
ok($a && ref($a) eq 'HASH');

$a = $h->messages({ zone => 'dicom_cid' });
ok($a && ref($a) eq 'HASH');

$a = $h->messages({ zone => 'hl7_cid' });
ok($a && ref($a) eq 'HASH');

$a = $h->modules;
ok($a && ref($a) eq 'ARRAY');

my $h1 = SOMI::Logs::History->new({ direction => 'backward' });
ok($h1);


done_testing();
