use Test::More;

my $tests = 0;

BEGIN { use_ok('SOMI::Model::Storages') }

#########################

my $x = SOMI::Model::Storages::load_storage();
ok( $x, 'open storage' );

my $studies = $x->studies;

ok( $studies, 'get studies' );

for my $suid ( @{$studies} ) {
    my $study = $x->study($suid);
    ok($study);

    my $rs = $study->sends;
    ok($rs);

    for (my $i=0; $i < $rs->num; $i++) {
        my $r = $rs->send_path($i);
        ok($r);
    }
}

done_testing();
