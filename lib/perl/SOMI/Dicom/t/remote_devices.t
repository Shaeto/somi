use Test::More;

my $tests = 0;

BEGIN {
 use_ok('SOMI::Dicom::RemoteDevices');
}

#########################

my $r = SOMI::Dicom::RemoteDevices->new;
ok( defined($r->num) );
for (my $i = 0; $i < $r->num; $i++) {
    my $x = $r->device($i);
    ok($x, "load by index $i");
    if ($x) {
	my $x1 = $r->device( { ae => $x->ae } );
        if (!$x1) {
    	    # may be multiple devices with this AE ?
    	    my $xm = $r->devices( { ae => $x->ae } );
	    ok (defined($xm) && ref($xm) eq 'ARRAY' && scalar(@{$xm}) > 1, 'load by AE ' . $x->ae);
	} else {
	    ok ($x1);
	}
    }
}

done_testing();
