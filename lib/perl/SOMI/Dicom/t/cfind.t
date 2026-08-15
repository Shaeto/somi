use Test::More;

BEGIN { use_ok('SOMI::Dicom::LocalDevices') }
BEGIN { use_ok('SOMI::Dicom::Dataset') }

use Data::Dumper;

my $tests = 0;

my $x = SOMI::Dicom::LocalDevices->new();
ok( $x, 'get list of local dicom devices' );

my $a = $x->devices( { storage => 'default' } );
ok( $a, 'list of local devices' );

foreach my $d ( @{$a} ) {
    if ( $d->tls ) {
        diag( "use TLS local device " . $d->url );

        ok( $d->storage eq 'default' );

        my $dset = SOMI::Dicom::Dataset->new;
        ok($dset);
        ok( $dset->create );
        ok( $dset->set( 'PatientName',        '' ) );
        ok( $dset->set( 'QueryRetrieveLevel', 'STUDY' ) );

        # do cfind using the same ae
        my $r = $d->cfind( $d->ae, $dset );
        ok( $r, 'cfind request' );
        if ($r) {
            diag( ' found ' . scalar( @{$r} ) . ' studies' );
            my $size = scalar( @{$r} );
            for ( my $i = 0 ; ( $i < 5 ) && ( $i < $size ) ; $i++ ) {
                diag( "#$i patient name is '" . $r->[$i]->dataset->get('PatientName')->getValue . "'" );
            }
        }
        else {
            diag( "error: " . $d->error );
            diag( "warning: " . $d->warn );
        }
	last;
    }
}

foreach my $d ( @{$a} ) {
    if ( ! $d->tls ) {
        diag( "use NON-TLS local device " . $d->url );

        ok( $d->storage eq 'default' );

        my $dset = SOMI::Dicom::Dataset->new;
        ok($dset);
        ok( $dset->create );
        ok( $dset->set( 'PatientName',        '' ) );
        ok( $dset->set( 'QueryRetrieveLevel', 'STUDY' ) );

        # do cfind using the same ae
        my $r = $d->cfind( $d->ae, $dset );
        ok( $r, 'cfind request' );
        if ($r) {
            diag( ' found ' . scalar( @{$r} ) . ' studies' );
            my $size = scalar( @{$r} );
            for ( my $i = 0 ; ( $i < 5 ) && ( $i < $size ) ; $i++ ) {
                diag( "#$i patient name is '" . $r->[$i]->dataset->get('PatientName')->getValue . "'" );
            }
        }
        else {
            diag( "error: " . $d->error );
            diag( "warning: " . $d->warn );
        }
	last;
    }
}

done_testing();
