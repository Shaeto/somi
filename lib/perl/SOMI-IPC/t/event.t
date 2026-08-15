use strict;
use warnings;

use Test::More;
use Data::Dumper;
use Data::UUID;

use lib '..';

my $tests => 0;

BEGIN { use_ok('SOMI::IPC::Event'); }

use File::Temp qw/ tempfile tempdir /;

my $tempdir = tempdir( 'unit.event.t.XXXXXX', TMPDIR => 1, CLEANUP => 1 );
ok( $tempdir && -d $tempdir, "create tmp dir $tempdir" );

my $uuid = Data::UUID->new();

ok($uuid);

my $str_uuid = $uuid->create_str();
ok($str_uuid);
my $e = SOMI::IPC::Event->new($str_uuid, "TEST-EVENT-0001");
ok($e);

$e->sender('hello');
$e->recipient('world');
$e->inreply2uid('myid');
$e->body('body');
$e->flags('flags');

ok($e->store($tempdir));

ok(my $re = SOMI::IPC::Event->load($tempdir));

#diag(Dumper($re));

ok($re->uid eq $str_uuid);
ok($re->sender eq 'hello');
ok($re->recipient eq 'world');
ok($re->inreply2uid eq 'myid');
ok($re->body eq 'body');
ok($re->flags eq 'flags');

my $pkt = $e->packet;
ok($pkt, 'export event to packet');

my $e_pkt = SOMI::IPC::Event->new( $pkt );
ok($e_pkt->uid eq $re->uid);

done_testing();
