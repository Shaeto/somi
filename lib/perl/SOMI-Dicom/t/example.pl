#!/usr/bin/perl

use strict;
use warnings;

use lib '../blib/lib';
use lib '../blib/arch';

sub dcmdump {
    my $lvl = shift;
    my $o   = shift;

    my $prep = '';

    for ( my $l = 1 ; $l <= $lvl ; $l++ ) {
        $prep .= '  ';
    }

    if ( $o->isLeaf ) {

        # element

        print $prep . '('
          . sprintf( "%04x", $o->group ) . ','
          . sprintf( "%04x", $o->element ) . ")  ["
          . $o->VR . ']  ['
          . $o->vm . ']  ['
          . $o->tagName . ']  ';
        if ( $o->VR eq 'OW' || $o->VR eq 'OB' ) {
            print "<...>\n";
        }
        else {
            print '<' . ( $o->getValue || '' ) . ">\n";
        }
    }
    else {
        if ( $o->VR eq 'SQ' ) {
            print $prep . '('
              . sprintf( "%04x", $o->group ) . ','
              . sprintf( "%04x", $o->element ) . ")  ["
              . $o->VR . ']  ['
              . $o->vm . ']  ['
              . $o->tagName . "]\n";
        }

        # get number of items
        my $num = $o->card;

        # iterate items
        for ( my $i = 0 ; $i < $num ; $i++ ) {
            my $item = $o->get($i);

            #      print $prep . "item $i [\n";
            dcmdump( $lvl + 1, $item );

            #      print $prep . "]\n";
        }
    }
}

use SOMI::Dicom::DcmFile;

my $x = new SOMI::Dicom::DcmFile();

$x->open('./test.dcm');

my $dset = $x->dataset();

dcmdump( 0, $dset );
