package SOMI::Test::Dicom;

use strict;
use warnings;

use Data::Dumper;
use SOMI::Dicom::UID;
use SOMI::Dicom::DcmFile;

use File::Temp qw/ tempfile tempdir /;

# create test dicom image width x height
# returns SOMI::Dicom::DcmFile
sub create_image {
    my $params = shift || {};

    my $SOPClassUID = SOMI::Dicom::UID::UID_SecondaryCaptureImageStorage;
    my $XferUID     = SOMI::Dicom::UID::UID_LittleEndianExplicitTransferSyntax;

    my $uid;
    if ( exists $params->{SOPInstanceUID} ) {
        $uid = $params->{SOPInstanceUID};
    }
    else {
        $uid = SOMI::Dicom::newUid();
    }

    my $study_uid;
    if ( exists $params->{StudyInstanceUID} ) {
        $study_uid = $params->{StudyInstanceUID};
    }
    else {
        $study_uid = SOMI::Dicom::newUid();
    }

    my $series_uid;
    if ( exists $params->{SeriesInstanceUID} ) {
        $series_uid = $params->{SeriesInstanceUID};
    }
    else {
        $series_uid = SOMI::Dicom::newUid();
    }

    my $accnum   = "G00001";
    my $patname  = "TEST^TEST";
    my $patid    = "TEST00000001";
    my $modality = "SC";
    my $instname = "SOMI Unit Testing";
    my $station  = "SOMI Test Station";
    my $operator = "test";
    my $studyid  = "STUDY00000001";

    my $dcm = SOMI::Dicom::DcmFile->new();
    $dcm->create();

    $dcm->set( "SpecificCharacterSet",    "ISO_IR 100" );
    $dcm->set( "MediaStorageSOPClassUID", $SOPClassUID );
    $dcm->set( "TransferSyntaxUID",       $XferUID );
    $dcm->set( "SOPClassUID",             $SOPClassUID );
    $dcm->set( "SOPInstanceUID",          $uid );

    $dcm->set( "StudyInstanceUID",  $study_uid );
    $dcm->set( "SeriesInstanceUID", $series_uid );
    $dcm->set( "AccessionNumber",   $accnum );
    $dcm->set( "Modality",          $modality );
    $dcm->set( "StudyID",           $studyid );

    $dcm->set( "InstitutionName", $instname );
    $dcm->set( "StationName",     $station );

    $dcm->set( "OperatorsName", $operator );

    $dcm->set( "PatientName", $patname );
    $dcm->set( "PatientID",   $patid );

    my $SamplesPerPixel = $params->{SamplesPerPixel} || 3;
    $dcm->set( "SamplesPerPixel", $SamplesPerPixel );

    my $PhotometricInterpretation = $params->{PhotometricInterpretation} || 'RGB';
    $dcm->set( "PhotometricInterpretation", $PhotometricInterpretation );

    my $width  = $params->{Columns} || 128;
    my $height = $params->{Rows}    || 128;

    $dcm->set( "Columns", $width );
    $dcm->set( "Rows",    $height );

    my $BitsAllocated = $params->{BitsAllocated} || 8;
    $dcm->set( "BitsAllocated", $BitsAllocated );

    my $BitsStored = $params->{BitsStored} || 8;
    $dcm->set( "BitsStored", $BitsStored );

    my $HighBit = $params->{HighBit} || ( $BitsStored - 1 );
    $dcm->set( "HighBit", $HighBit );

    my $PixelRepresentation = $params->{PixelRepresentation} || 0;
    $dcm->set( "PixelRepresentation", $PixelRepresentation );

    my $PlanarConfiguration = $params->{PlanarConfiguration} || 0;
    $dcm->set( "PlanarConfiguration", $PlanarConfiguration );

    my $NumberOfFrames = $params->{NumberOfFrames} || 1;
    $dcm->set( "NumberOfFrames", $NumberOfFrames );

    my $WindowCenter = $params->{WindowCenter};
    $dcm->set( "WindowCenter", $WindowCenter ) if defined($WindowCenter);

    my $WindowWidth = $params->{WindowWidth};
    $dcm->set( "WindowWidth", $WindowWidth ) if defined($WindowWidth);

    my $RescaleIntercept = $params->{RescaleIntercept};
    $dcm->set( "RescaleIntercept", $RescaleIntercept ) if defined($RescaleIntercept);

    my $RescaleSlope = $params->{RescaleSlope};
    $dcm->set( "RescaleSlope", $RescaleSlope ) if defined($RescaleSlope);

    my $RescaleType = $params->{RescaleType};
    $dcm->set( 'RescaleType', $RescaleType ) if defined($RescaleType);

    # PixelSequence

    my $pxl = $params->{PixelData};

    if ( !defined($pxl) ) {
        my $bpp    = $SamplesPerPixel * ( $BitsAllocated > 8 ? 2 : 1 );
        my @pixels = (0) x ( $width * $height * $bpp );
        $pxl = pack( "C*", @pixels );
    }

    $dcm->dataset->setPixelData( "PixelData", "1.2.840.10008.1.2.1", "OB", $pxl );

    return $dcm;
}

sub create_video {
    my $params = shift || {};

    my $SOPClassUID = SOMI::Dicom::UID::UID_SecondaryCaptureImageStorage;
    my $XferUID     = SOMI::Dicom::UID::UID_MPEG4HighProfileLevel4_1TransferSyntax;

    my $uid;
    if ( exists $params->{SOPInstanceUID} ) {
        $uid = $params->{SOPInstanceUID};
    }
    else {
        $uid = SOMI::Dicom::newUid();
    }

    my $study_uid;
    if ( exists $params->{StudyInstanceUID} ) {
        $study_uid = $params->{StudyInstanceUID};
    }
    else {
        $study_uid = SOMI::Dicom::newUid();
    }

    my $series_uid;
    if ( exists $params->{SeriesInstanceUID} ) {
        $series_uid = $params->{SeriesInstanceUID};
    }
    else {
        $series_uid = SOMI::Dicom::newUid();
    }

    my $accnum   = "G00001";
    my $patname  = "TEST^TEST";
    my $patid    = "TEST00000001";
    my $modality = "SC";
    my $instname = "SOMI Unit Testing";
    my $station  = "SOMI Test Station";
    my $operator = "test";
    my $studyid  = "STUDY00000001";

    my $dcm = SOMI::Dicom::DcmFile->new();
    $dcm->create();

    $dcm->set( "SpecificCharacterSet",    "ISO_IR 100" );
    $dcm->set( "MediaStorageSOPClassUID", $SOPClassUID );
    $dcm->set( "TransferSyntaxUID",       $XferUID );
    $dcm->set( "SOPClassUID",             $SOPClassUID );
    $dcm->set( "SOPInstanceUID",          $uid );

    $dcm->set( "StudyInstanceUID",  $study_uid );
    $dcm->set( "SeriesInstanceUID", $series_uid );
    $dcm->set( "AccessionNumber",   $accnum );
    $dcm->set( "Modality",          $modality );
    $dcm->set( "StudyID",           $studyid );

    $dcm->set( "InstitutionName", $instname );
    $dcm->set( "StationName",     $station );

    $dcm->set( "OperatorsName", $operator );

    $dcm->set( "PatientName", $patname );
    $dcm->set( "PatientID",   $patid );

    $dcm->set( "SamplesPerPixel",           3 );
    $dcm->set( "PhotometricInterpretation", 'YBR_PARTIAL_420' );

    my $width  = 512;
    my $height = 512;

    $dcm->set( "Columns",             $width );
    $dcm->set( "Rows",                $height );
    $dcm->set( "BitsAllocated",       8 );
    $dcm->set( "BitsStored",          8 );
    $dcm->set( "HighBit",             7 );
    $dcm->set( "PixelRepresentation", 0 );
    $dcm->set( "PlanarConfiguration", 0 );

    if ( !-x '/usr/bin/ffmpeg' ) {
        return undef;
    }

    my ( $fh, $tmpfilename ) = tempfile();

    system( "/usr/bin/ffmpeg -y -loglevel panic -f lavfi -i testsrc=duration=10:size="
          . $width . "x"
          . $height
          . ":rate=30 -pix_fmt yuv420p -f mp4 $tmpfilename > /dev/null 2>&1" );

    if ( !-s $tmpfilename ) {
        return undef;
    }

    # WindowCenter
    # WindowWidth
    # RescaleIntercept
    # RescaleSlope
    # RescaleType

    # PixelSequence

    open( INFILE, "<", $tmpfilename ) or return undef;

    my ( $buffer, $pixels );

    while ( ( read( INFILE, $buffer, 65536 ) ) != 0 ) {
        $pixels .= $buffer;
    }

    $dcm->dataset->setPixelData( "PixelData", "1.2.840.10008.1.2.4.102", "OB", $pixels );

    close INFILE;

    unlink $tmpfilename if -f $tmpfilename;

    return $dcm;
}

1;
__END__

=head1 NAME
SOMI::Test::Dicom

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
