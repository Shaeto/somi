use strict;
use warnings;

use lib '../../..';

use SOMI::Model::Storages;

my $x = SOMI::Model::Storages::load_storage('default');

my $studies = $x->studies;

exit(-1) unless $studies;

for my $suid ( @{$studies} ) {
    print "study " . $suid . "\n";
    my $study = $x->study($suid);

    print "number of series " . $study->num . "\n";
    for ( my $i = 0 ; $i < $study->num ; $i++ ) {
        my $series = $study->series(0);

        print '.. ['
          . $series->dataset->getValueDef( '', 'SeriesNumber' )
          . '] Date: '
          . $series->dataset->getValueDef( '00000000', 'SeriesDate' )
          . ' Time: '
          . $series->dataset->getValueDef( '000000', 'SeriesTime' )
          . ' Description: '
          . $series->dataset->getValueDef( '', 'SeriesDescription' ) . ' number of images: ' . $series->num . "\n";
    }
}
