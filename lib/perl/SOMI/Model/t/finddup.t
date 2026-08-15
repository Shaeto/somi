use Test::More;

use Data::Dumper;
use DateTime;
use DateTime::TimeZone;
my $tests = 0;

BEGIN { use_ok('SOMI::Model::Storages') }

#########################

our $LocalTZ = DateTime::TimeZone->new( name => 'local' );

sub my_datetime {
    my $t = shift;

    return '--/--/--' unless $t;

    my $dt = DateTime->from_epoch( epoch => $t, time_zone => $LocalTZ );

    return $dt->strftime('%x %X %Z');
}

my $x = SOMI::Model::Storages::load_storage();
ok( $x, 'open storage' );
diag( $x->name );

my $studies = $x->studies;
ok( $studies, 'get studies' );

my $max_find = 5;

print STDERR "looking for studies with duplicates objects [storage " . $x->name . "]...\n";

for my $suid ( @{$studies} ) {
    my $study = $x->study($suid);
    ok($study);

    my $f = 0;
    for ( my $si = 0 ; $si < $study->num ; $si++ ) {
        my $series = $study->series($si);

	ok($series, "load series $si study " . $x->name . ":$suid");
        for ( my $oi = 0 ; $oi < $series->num ; $oi++ ) {
            my $obj = $series->object($oi);

            if ($obj->numdups) {
                print STDERR "Study $suid, series " . $series->uid . ", image " . $obj->uid . " has " . $obj->numdups . " duplicates\n";

                for (my $di = 0; $di < $obj->numdups; $di++) {
                    my $dup = $obj->dup($di);
#                    print STDERR Dumper($dup);
                    print STDERR "\t\t dup $di: " . "sop=" . $dup->sop . ", xfr=" . $dup->xfr . "\n";
		    $f = 1;
                }
            }
        }
    }
    if ($f && --$max_find <= 0) { last; }
}

done_testing();
