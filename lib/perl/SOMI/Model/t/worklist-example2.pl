#!/usr/bin/perl

use v5.10;

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::DateTime;
use SOMI::Model::Worklist;

# example 1
# find and delete orders

my $storage_name = 'default';

# open worklist
my $w = SOMI::Model::Worklist->new($storage_name);

my $accnum = 'MyACCNUM';
my ( $orders, $code, $msg ) = $w->find_order( { 'AccessionNumber' => $accnum } );

if ( scalar( @{$orders} ) ) {
    say "Found " . scalar( @{$orders} ) . " orders for Accession Number $accnum";
    foreach my $order ( @{$orders} ) {
        say "Removing order " . $order->uid;
        my $res;

        ( $res, $code, $msg ) = $w->delete_order( $order->uid );
        if ($res) {
            say "Success!!!";
        }
        else {
            say "FAILED!!!";
        }
    }
}
else {
    say "Found zero orders for Accession Number $accnum";
}
