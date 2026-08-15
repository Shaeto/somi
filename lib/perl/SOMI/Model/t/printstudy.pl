#!/usr/bin/perl

use strict;
use warnings;

use Carp;

#use utf8;

use lib '../../..';

use Encode;
use Data::Dumper;
use SOMI::Model::Storages;
use DateTime;
use DateTime::TimeZone;

our $LocalTZ = DateTime::TimeZone->new( name => 'local' );

sub my_datetime {
    my $t = shift;

    return '--/--/--' unless $t;

    my $dt = DateTime->from_epoch( epoch => $t, time_zone => $LocalTZ );

    return $dt->strftime('%x %X %Z');
}

my $storage_name = 'default';

my $x = SOMI::Model::Storages::load_storage($storage_name);

croak "Failed to open storage $storage_name!" unless $x;

my $studies = $x->studies;

croak "Failed to get list of studies!" unless $studies;

croak "No studies in the storage!" unless scalar( @{$studies} );

#my $study_uid = $studies->[0];
#my $study_uid = '5.4.45.6.3.2.34.56.7';
#my $study_uid = '6.5.6.7.8.5.4.5.6.765';
#my $study_uid = '1.2.3.4.5.666.777.333.448';
#my $study_uid = '1.2.643.2.133.3.2186018202.7044.1371221144.817';
#my $study_uid = '1.3.12.2.1107.5.2.6.23030.30000013033005511125000000025';
#my $study_uid = '15.26.37.48.59.11.22.33.44.55';
my $study_uid = '1.3.6.1.4.1.5962.1.2.0.1175775772.5729.0';

#my $study_uid = '1.2.124.113532.192.168.133.14.20090331.95226.728185';
#my $study_uid = '2.16.840.1.113786.1.495.59.513992833.803';
my $study = $x->study($study_uid);
my $pat   = $study->patient;

print "Patient info\n";
print Dumper("сраная кошка");
print Dumper( $pat->name );
print Dumper( Encode::encode_utf8( $pat->name ) );
my $pn = $pat->name;
if ( !utf8::downgrade( $pn, 1 ) ) { print "failed to downgrade !\n"; }
print Dumper($pn);
print "Patient Name: " . $pat->name . "\n";
print "Patient Id: " . $pat->id . "\n";
print "Patient Birthdate: " . $pat->dob . "\n";
print "Patient Sex: " . $pat->sex . "\n";

print "\n";

print "Identifying\n";
print "Accession Number: " . $study->accnum . "\n";
print "Modalities: " . join( ", ", @{ $study->modalities } ) . "\n";
print "Institutions: " . join( ", ", @{ $study->institutions } ) . "\n";

print "\n";

print "Study\n";
print "Source Host:" . $study->src_host . "\n";
print "Source AE:" . $study->src_ae . "\n";

print "Dest Host:" . $study->dst_host . "\n";
print "Dest AE:" . $study->dst_ae . "\n";
print "Dest Port:" . $study->dst_port . "\n";
print "Created:" . my_datetime( $study->created ) . "\n";
print "Modified:" . my_datetime( $study->modified ) . "\n";
print "Series:" . $study->num . "\n";
print "Images:" . $study->num_objects . "\n";
print "DICOM Size:" . $study->dicom_size . "\n";
print "Graph: " . Dumper( $study->graph( undef, undef, 0.5 ) ) . "\n";

print "\n";
print "Images\n";

# make list of series by time to sort it later
my %series_by_time = ();
for ( my $si = 0 ; $si < $study->num ; $si++ ) {
    my $series = $study->series($si);

    $series_by_time{$si} = $series->created;
}

my $study_src_ae   = $study->src_ae;
my $study_src_host = $study->src_host;

# okay now iterate through series sorted by unix time
foreach my $series_idx (
    sort { $series_by_time{$a} <=> $series_by_time{$b} }
    keys %series_by_time
  )
{
    my $series = $study->series($series_idx);
    print "Series ["
      . $series->modality
      . "] number: "
      . $series->number
      . ", uid: "
      . $series->uid
      . ", arrived: "
      . my_datetime( $series_by_time{$series_idx} );

    print ", size: " . $series->dicom_size;

    print "\n";

    # now get list of images and sort by time
    my %objects_by_time = ();
    for ( my $i = 0 ; $i < $series->num ; $i++ ) {
        my $obj = $series->object($i);

        $objects_by_time{$i} = $obj->created;
    }

    foreach my $object_idx (
        sort { $objects_by_time{$a} <=> $objects_by_time{$b} || $a <=> $b }
        keys %objects_by_time
      )
    {
        my $obj = $series->object($object_idx);

        print "\timage number: " . $obj->number . ", uid: " . $obj->uid;

        print ", sop: " . $obj->sop(1);
        print ", xfr: " . $obj->xfr(1);

        print ", arrived: " . my_datetime( $obj->created );

        if ( $obj->numdups ) {
            print ", !replaced: " . my_datetime( $obj->dup(0)->created );
        }

        # check if image is came from another source, not sure if we need to do this but definitely useful info
        if ( $obj->src_ae ne $study_src_ae || $obj->src_host ne $study_src_host ) {
            print ", src ae: " . $obj->src_ae . ", src host: " . $obj->src_host;
        }

        print ", size: " . $obj->dicom_size;

        print "\n";
    }
}
