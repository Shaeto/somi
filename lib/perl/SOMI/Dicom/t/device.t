use Test::More tests => 5;

BEGIN {
 use_ok('SOMI::Dicom::Device');
}

#########################

my $x = SOMI::Dicom::Device->new({ ae => 'myae', host => 'myhost', port => 104 });
ok( $x, 'new dicom device object' );
ok( $x->ae, 'device ae');
ok( $x->host, 'device host');
ok( $x->port, 'device port');
