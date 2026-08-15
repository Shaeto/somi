#!/usr/bin/perl

use strict;
use warnings;

use SOMI::Lib;

use Data::Dumper;
use SOMI::IPC::Client;

print "registering new ipc client...\n";

my $c = SOMI::IPC::Client->new('perl-test-ipc-client');

print "waiting for event...\n";

while (1) {
    my $e = $c->read_event(3);

    if ($e) {
        print 'New message = ' . Dumper($e) . "\n\n";

        print "Has hl7 message in " . $e->hl7_file_path . "\n"   if $e->hl7_file_path;
        print "Has json message in " . $e->json_file_path . "\n" if $e->json_file_path;
        print "Has dicom message in " . $e->dcm_file_path . "\n" if $e->dcm_file_path;

        # remove event folder if exists
        $e->unlink();
    }
    print ".\n";
}
