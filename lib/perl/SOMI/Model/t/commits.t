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

my $storage_name = 'default';

my $x = SOMI::Model::Storages::load_storage($storage_name);
ok( $x, 'open storage' );
diag( $x->name );

my $studies = $x->studies;
ok( $studies, 'get studies' );

print STDERR "looking for studies with commited objects [storage " . $x->name . "]...\n";

my $found = 0;

for my $suid ( @{$studies} ) {
    my $study = $x->study($suid);
    ok($study);

    for ( my $si = 0 ; $si < $study->num ; $si++ ) {

        # get list of all study images uids
        my $objects = $study->objects;

        if ($objects) {

            # first step - check manual sends
            my $sends = $study->sends;

            # iterate over manual send destinations
            for ( my $is = 0 ; $is < $sends->num ; $is++ ) {
                my $send_path = $sends->send_path($is);

                # iterate over the selected destination sends (events)
                for ( my $is1 = 0 ; $is1 < $send_path->num ; $is1++ ) {
                    my $send = $send_path->send($is1);

                    # check if there is commit requests
                    if ( $send->commited ) {

                        # okay now check list of commited images
                        # iterate over study image uid/sop class
                        for my $el ( @{$objects} ) {

                            # $el is ref to array (<image uid>, <image sop class uid>)
                            my $object_uid = $el->[0];
                            my ( $send_commit_time, $send_commit_status ) = $send->uid_commit_status($object_uid);

                            if ( defined($send_commit_time) ) {
                                print STDERR "Found send commit for "
                                  . $x->name . ":"
                                  . $object_uid
                                  . my_datetime($send_commit_time)
                                  . ", status '"
                                  . $send_commit_status . "'\n";
                                $found++;
                            }
                        }
                    }
                }
            }

            # second stage check routes
            my $routes = $study->routes;

            if ( $routes ) {

                # iterate over route destinations
                for ( my $is = 0 ; $is < $routes->num ; $is++ ) {
                    my $route = $routes->route($is);

                    # check if there is commit requests
                    if ( $route->commited ) {

                        # iterate over study image uid/sop class
                        for my $el ( @{$objects} ) {

                            # $el is ref to array (<image uid>, <image sop class uid>)
                            my $object_uid = $el->[0];
                            my ( $send_commit_time, $send_commit_status ) = $route->uid_commit_status($object_uid);

                            if ( defined($send_commit_time) ) {
                                print STDERR "Found ROUTE commit for "
                                  . $x->name . ":"
                                  . $object_uid
                                  . my_datetime($send_commit_time)
                                  . ", status '"
                                  . $send_commit_status . "'\n";
                                $found++;
                            }
                        }
                    }
                }
            }
        }
    }
    last if ( $found >= 20 );
}

done_testing();
