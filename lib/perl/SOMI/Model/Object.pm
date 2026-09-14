package SOMI::Model::Object;
use strict;
use warnings;
use v5.10;

use SOMI::Const;
use SOMI::Model::Duplicate;
use SOMI::Dsi::Dataset;
use SOMI::Dicom::DcmFile;
use SOMI::Utils::Parser;

#### Class Methods ####

sub new {

    # constructor
    my $class       = shift;
    my $storage     = shift;
    my $study_uid   = shift;
    my $object_uid  = shift;
    my $object_data = shift;

    my $self = {
        storage     => $storage,
        study_uid   => $study_uid,
        uid         => $object_uid,
        data        => $object_data,
        cached_dups => {},
        cached_a    => undef
    };

    $self->{dsi} = undef;

    bless $self, $class;
    return $self;
}

# return storage name
sub storage_name {
    my $self = shift;

    return $self->{storage}->name;
}

# return ref to storage class
sub storage {
    my $self = shift;

    return $self->{storage};
}

# return study instance uid
sub study {
    my $self = shift;

    return $self->{study_uid} if exists $self->{study_uid};

    return $self->dsi->getValueDef( '', 0x0020, 0x000d );
}

# return series instance uid
sub series {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0020, 0x000e );
}

# return the object full path (for disk storages) without the file extension
sub path {
    my $self = shift;

    return $self->dcm_path;
}

# return the object full path (for disk storages) without the file extension
sub dcm_path {
    my $self = shift;

    return $self->{_dcm_path} if exists $self->{_dcm_path};

    my $path =
      $self->storage->object_dcm_path( $self->{study_uid}, $self->{uid} );

    $self->{_dcm_path} = $path;

    return $path;
}

# return the object full path (for disk storages) without the file extension
sub dsi_path {
    my $self = shift;

    return $self->{_dsi_path} if exists $self->{_dsi_path};

    my $path =
      $self->storage->object_dsi_path( $self->{study_uid}, $self->{uid} );

    $self->{_dsi_path} = $path;

    return $path;
}

# get object TOTAL size
sub size {
    my $self = shift;

    my $dcm_path = $self->dcm_path;
    my $dsi_path = $self->dsi_path;

    return ( ( -s ( $dcm_path . '.dcm' ) ) || 0 ) + ( ( -s ( $dsi_path . '.dsi' ) ) || 0 );
}

# get object DICOM size in bytes
sub dicom_size {
    my $self = shift;

    my $path = $self->dcm_path;

    return ( -s ( $path . '.dcm' ) ) || 0;
}

sub dsi {
    my $self = shift;

    if ( !exists( $self->{dsi} ) || !$self->{dsi} ) {
        my $path = $self->dsi_path;

        my $dsi = SOMI::Dsi::Dataset->new( $path . '.dsi' );
        return undef unless $dsi && $dsi->is_ok;

        $self->{dsi} = $dsi;
    }

    return $self->{dsi};
}

sub dcm {
    my $self    = shift;
    my $charset = shift || '';

    if ( !exists( $self->{dcm} ) || !$self->{dcm} ) {
        my $path = $self->dcm_path;
        $self->{dcm} = SOMI::Dicom::DcmFile->new( $path . '.dcm', $charset );
    }
    return $self->{dcm};
}

sub dataset {
    my $self = shift;

    return $self->dsi->dataset;
}

sub is_ok {
    my $self = shift;

    return 1 if $self->size;

    return 0;
}

sub uid {
    my $self = shift;

    return $self->{uid};
}

# get number of received object duplicates
sub numdups {
    my $self = shift;

    my $d = $self->{data}->{dups};
    return 0 if !$d || $d->isLeaf();

    return $d->cardStr();
}

sub num_dups {
    return numdups(@_);
}

sub dup {
    my $self  = shift;
    my $index = shift || 0;

    my $d = $self->{data}->{dups};
    return undef if !$d || $d->isLeaf();

    return $self->{cached_dups}->{$index}
      if exists $self->{cached_dups}->{$index};

    my $n = $d->getStr($index);

    return undef unless $n;

    my $dup = SOMI::Model::Duplicate->new($n);

    $self->{cached_dups}->{$index} = $dup;

    return $dup;
}

# get object instance number
sub number {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getValueDef( '', 0x0020, 0x0013 ) || '';
}

# get number of image frames
sub num_frames {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 1, 0x0028, 0x0008 ) || 1;
}

# get image width
sub cols {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0011 ) || 0;
}

# get image height
sub rows {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0010 ) || 0;
}

# get number of samples per pixel
sub spp {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0002 ) || 0;
}

# calculate number of bytes per sample
sub bps {
    my $self = shift;

    my $bits = $self->bits_allocated;

    return ( ( $bits + 7 ) & 0xF8 ) / 8;
}

sub bits_allocated {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0100 ) || 0;
}

sub bits_stored {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0101 ) || 0;
}

sub high_bit {
    my $self = shift;

    return 0 unless $self->dsi;

    return $self->dsi->getValueDef( 0, 0x0028, 0x0102 ) || 0;
}

# calculate single uncompressed frame size in bytes
sub frame_size {
    my $self = shift;

    return $self->bps * $self->spp * $self->rows * $self->cols;
}

# get image type(s), return array ref
sub type {
    my $self = shift;

    my @types = ();

    return \@types unless $self->dsi;

    my $type = $self->dsi->getValueDef( '', 0x0008, 0x0008 ) || '';

    @types = split( '\\\\', $type );

    return \@types;
}

# get image window Center, return array ref
sub window_center {
    my $self = shift;

    my @values = ();

    return \@values unless $self->dsi;

    my $value = $self->dsi->getValueDef( '', 0x0028, 0x1050 ) || '';

    @values = split( '\\\\', $value );

    return \@values;
}

# get image window Width, return array ref
sub window_width {
    my $self = shift;

    my @values = ();

    return \@values unless $self->dsi;

    my $value = $self->dsi->getValueDef( '', 0x0028, 0x1051 ) || '';

    @values = split( '\\\\', $value );

    return \@values;
}

# get slice thickness
sub slice_thickness {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getValueDef( '', 0x0018, 0x0050 ) || '';
}

# get slice location
sub slice_location {
    my $self = shift;

    return '' unless $self->dsi;

    # todo, need backup solution check oviyam code

    return $self->dsi->getValueDef( '', 0x0020, 0x1041 ) || '';
}

# get pixel spacing
sub pixel_spacing {
    my $self = shift;

    my @values = ();

    return \@values unless $self->dsi;

    my $value = $self->dsi->getValueDef( '', 0x0028, 0x0030 ) || '';

    @values = split( '\\\\', $value );

    return \@values;
}

# get image orientation array ref
sub orientation {
    my $self = shift;

    my @values = ();

    return \@values unless $self->dsi;

    my $value = $self->dsi->getValueDef( '', 0x0020, 0x0037 ) || '';

    @values = split( '\\\\', $value );

    return \@values;
}

# get image position array ref
sub position {
    my $self = shift;

    my @values = ();

    return \@values unless $self->dsi;

    my $value = $self->dsi->getValueDef( '', 0x0020, 0x0032 ) || '';

    @values = split( '\\\\', $value );

    return \@values;
}

# get image orientation labels or undef if failed to calculate
sub orientation_labels {
    my $self = shift;

    require SOMI::Math::ImageOrientation;

    my $o = $self->orientation;

    return SOMI::Math::ImageOrientation::getOrientation($o);
}

# get referenced image uid
sub ref_uid {
    my $self = shift;

    return '' unless $self->dsi;

    my $refseq = $self->dsi->get( 0x0008, 0x1140 );

    return '' unless $refseq && !$refseq->isLeaf && $refseq->card > 0;

    my $value = $refseq->getValueDef( '', 0x0008, 0x1155 ) || '';
}

# get frame of reference uid
sub ref_frame_uid {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getValueDef( '', 0x0020, 0x0052 ) || '';
}

sub src_host {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'src_host' );
}

sub src_ae {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'src_ae' );
}

sub dst_ae {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'dst_ae' );
}

sub dst_port {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'dst_port' );
}

sub dst_host {
    my $self = shift;

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'dst_addr' );
}

# object registration date/time in seconds (unix epoch)
sub created {
    my $self = shift;

    my $t = $self->receive_time_created;

    return int( $t / 1000 ) if $t;

    $t = $self->receive_time_end;
    return 0 unless defined($t);

    return int( $t / 1000 );
}

sub _normalize_receive_params {
    my $self = shift;

    return 0 unless exists( $self->{data} );

    if ( exists( $self->{data}->{a} ) ) {
        my $arrival_params = alist_to_hash( $self->{data}->{a} );
        if ( defined($arrival_params) ) {
            $self->{data} = { %{ $self->{data} }, %{$arrival_params} };
        }
        delete( $self->{data}->{a} );
    }

    return 1;
}

# object C-Store SCP association CID
sub receive_cid {
    my $self = shift;

    return $self->{data}->{cid} if exists( $self->{data}->{cid} );

    return '' unless $self->dsi;

    return $self->dsi->getStrValueDef( '', 'cid' );
}

# object receive begin date/time in milliseconds (unix epoch)
sub receive_time_start {
    my $self = shift;

    return ( $self->{data}->{t1} || 0 );
}

# object receive end date/time in milliseconds (unix epoch)
sub receive_time_end {
    my $self = shift;

    return ( $self->{data}->{t2} || 0 );
}

# object registration date/time in milliseconds (unix epoch)
sub receive_time_created {
    my $self = shift;

    return ( $self->{data}->{t3} || 0 );
}

# object data size in bytes (as received)
sub receive_size {
    my $self = shift;

    return ( $self->{data}->{s1} || 0 );
}

sub receive_xfr {
    my $self   = shift;
    my $pretty = shift;

    return undef unless $self->{data};

    return $pretty
      ? SOMI::Dsi::getXfrName( $self->{data}->{xfr} )
      : $self->{data}->{xfr};
}

sub receive_sop {
    my $self   = shift;
    my $pretty = shift;

    return undef unless $self->{data};

    return $pretty
      ? SOMI::Dsi::getUidName( $self->{data}->{sop} )
      : $self->{data}->{sop};
}

sub arrival {
    my $self = shift;

    return $self->{cached_a} if defined $self->{cached_a};

    my @ar = ( $self->receive_time_start, $self->receive_time_end, $self->receive_size );
    $self->{cached_a} = \@ar;

    return \@ar;
}

sub first_arrival {
    my $self = shift;

    return $self->{cached_first_arrival} if defined $self->{cached_first_arrival};

    my $ma = $self->arrival;
    return undef unless defined($ma);

    my @fa = @{$ma};

    my $num_dups = $self->numdups;
    if ($num_dups) {
        for ( my $i = 0 ; $i < $num_dups ; $i++ ) {
            my $d = $self->dup($i);
            if ($d) {
                my $da = $d->arrival;
                if ( defined($da) ) {
                    if ( $da->[0] < $fa[0] ) {
                        @fa = @{$da};
                    }
                }
            }
        }
    }

    $self->{cached_first_arrival} = \@fa;

    return \@fa;
}

sub xfr {
    my $self   = shift;
    my $pretty = shift;

    return undef unless $self->{data};

    return $pretty
      ? SOMI::Dsi::getXfrName( $self->{data}->{xfr} )
      : $self->{data}->{xfr};
}

sub class {
    my $self   = shift;
    my $pretty = shift;

    return undef unless $self->{data};

    return $pretty
      ? SOMI::Dsi::getUidName( $self->{data}->{sop} )
      : $self->{data}->{sop};
}

sub sop {
    return shift->class(@_);
}

sub sop_type {
    my $self = shift;

    return 'IMAGE' if SOMI::Dicom::isImageSOPClassUID( $self->class );

    return '';
}

sub modality {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0060 ) || '';
}

sub anatomic_regions {
    my $self = shift;

    my $ar = [];

    my $arsq = $self->dataset->get('AnatomicRegionSequence');

    if ($arsq) {
        for ( my $i = 0 ; $i < $arsq->card ; $i++ ) {
            my $item = $arsq->get($i);

            if ($item) {
                my $codeValue = $item->getValueDef( '', 'CodeValue' );
                if ($codeValue) {
                    push @{$ar},
                      [ $codeValue, $item->getValueDef( '', 'CodingSchemeDesignator' ), $item->getValueDef( '', 'CodeMeaning' ) ];
                }
            }
        }
    }

    return $ar;
}

sub procedure_codes {
    my $self = shift;

    my $pc = [];

    my $pcsq = $self->dataset->get('ProcedureCodeSequence');

    if ($pcsq) {
        for ( my $i = 0 ; $i < $pcsq->card ; $i++ ) {
            my $item = $pcsq->get($i);

            if ($item) {
                my $codeValue = $item->getValueDef( '', 'CodeValue' );
                if ($codeValue) {
                    push @{$pc},
                      [ $codeValue, $item->getValueDef( '', 'CodingSchemeDesignator' ), $item->getValueDef( '', 'CodeMeaning' ) ];
                }
            }
        }
    }

    return $pc;
}

sub is_pdf {
    my $self = shift;

    my $class = $self->class;

    return 1 if defined $class && $class eq '1.2.840.10008.5.1.4.1.1.104.1';

    return 0;
}

sub mime_type {
    return 'application/dicom';
}

# abstract method, should be implemented in Document/* classes
sub doc {
    my $self = shift;

    my $dcm_file = $self->path . '.dcm';

    my $tmpworkfile = SOMI::Const::TMP_PATH . '/tmp_jpg.' . $$ . time . rand(32768) . '.jpg';

    my $cmd = '/usr/bin/dcm2img --best-window --write-jpeg "' . $dcm_file . '" "' . $tmpworkfile . '"';

    if ( system( $cmd . '>/dev/null 2>&1' ) ) {

        # get error/response code ?

        unlink($tmpworkfile) if -f $tmpworkfile;

        return undef;
    }

    open( FILE, "<", $tmpworkfile ) || return undef;

    my $data;
    my $buf;

    while ( ( read( FILE, $buf, 65536 ) ) != 0 ) {
        $data .= $buf;
    }

    close FILE;

    unlink($tmpworkfile) if -f $tmpworkfile;

    return $data;
}

1;
__END__

=head1 NAME
SOMI::Model::Object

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
