use strict;
use warnings;

use Test::More;
use Data::UUID;

use lib '..';

my $tests => 0;

BEGIN { use_ok('SOMI::IPC'); }

my ($client1_name, $client2_name) = ('BOB-' . $$, 'ALICE-' . $$);

my $bob = SOMI::IPC::Client->new($client1_name);
ok($bob, "create first ipc client [$client1_name]");

my $alice = SOMI::IPC::Client->new($client2_name);
ok($alice, "create second ipc client [$client2_name]");

ok($bob->connect, "connect client 1 to ipc server");
ok($alice->connect, "connect client 2 to ipc server");

sleep 1;

my $e1 = SOMI::IPC::Event->new({ name => 'MY DEAR ALICE@', recipient => $client2_name, body => 'Hello World!' });

ok ($bob->send_event($e1));

my $e2 = $alice->read_event(3);
ok(defined($e2));

ok(length($e2->uid) && $e2->uid eq $e1->uid);
ok(length($e2->name) && $e2->name eq $e1->name);
ok($e2->body eq 'Hello World!');

my $e3 = SOMI::IPC::Event->new( { name => 'IN REPLY TO YOUR LAST MAIL: ' . $e2->name, recipient => $client1_name, body => 'Bender Rodriguez', inreply2uid => $e2->uid });
ok($e3);
ok($e3->flags('flags'));
ok($alice->send_event($e3));

my $e4 = $bob->read_event(3);
ok(defined($e4));

ok($e4->sender eq $client2_name);
ok($e4->body eq 'Bender Rodriguez');
ok($e4->inreply2uid eq $e1->uid);
ok($e4->flags eq 'flags');

$bob->disconnect;
$alice->disconnect;

$bob = undef; $alice = undef;

done_testing();
