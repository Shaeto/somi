#!/usr/bin/perl

# создание тестового test.dsi из test.dcm

use strict;
use warnings;

use lib '../blib/lib';
use lib '../blib/arch';

use SOMI::Dsi::Dataset;

my $dsi = new SOMI::Dsi::Dataset();
die "Failed to create dsi object" unless defined($dsi);
die "Failed to open test dcm" unless $dsi->openDicom('./test.dcm');

my $sq2 = $dsi->setStrMap('sq1')->setStrMap('sq2');
$sq2->setStr('int', 123);
$sq2->setStr('char', 'test string');
$sq2->setStr('int64', '1234567890123');
$sq2->setStr('double', '123.321');

$dsi->set(0x0008, 0x0070, 'N"ovoSc\'ript`');

$dsi->save("test.dsi.new");
