package SOMI::Model::Series;

use strict;
use warnings;
use v5.10;

use Scalar::Util qw(looks_like_number);

use SOMI::Dsi::Dataset;
use SOMI::Dicom::DcmFile;
use SOMI::Model::Object;
use SOMI::Model::Document;

#### Class Methods ####

sub new {

    # constructor
    my $class      = shift;
    my $storage    = shift;
    my $study_uid  = shift;
    my $series_uid = shift;

    # array of the series images
    my $images = shift;

    return undef
      unless scalar( @{$images} ) && defined($storage) && defined $study_uid && length $study_uid && defined $series_uid;

    my $self = {
        storage   => $storage,
        study_uid => $study_uid,
        uid       => $series_uid,
        images    => $images,
        cache     => {}
    };

    $self->{dsi} = undef;

    bless $self, $class;
    return $self;
}

sub uid {
    my $self = shift;

    return $self->{uid};
}

sub storage {
    my $self = shift;

    return $self->{storage};
}

sub storage_name {
    my $self = shift;

    return $self->{storage}->name;
}

sub object_uid {
    my $self = shift;
    my $idx  = shift || 0;

    return $self->{images}->[$idx]->{imageuid};
}

sub num {
    my $self = shift;

    return scalar( @{ $self->{images} } );
}

sub dsi_path {
    my $self = shift;

    my $image_uid = $self->object_uid;

    return $self->storage->object_dsi_path( $self->{study_uid}, $image_uid ) . '.dsi';
}

# returns series (first available image) DSI object
sub dsi {
    my $self = shift;

    if ( !exists( $self->{dsi} ) || !defined( $self->{dsi} ) ) {
        my $dsi = SOMI::Dsi::Dataset->new( $self->dsi_path );
        return undef unless $dsi && $dsi->is_ok;
        $self->{dsi} = $dsi;
    }

    return $self->{dsi};
}

sub dcm_path {
    my $self = shift;

    my $image_uid = $self->object_uid;

    return $self->storage->object_dcm_path( $self->{study_uid}, $image_uid ) . '.dcm';
}

# returns series (first available image) DICOM object
sub dcm {
    my $self    = shift;
    my $charset = shift || '';

    if ( !exists( $self->{dcm} ) || !defined( $self->{dcm} ) ) {
        $self->{dcm} = SOMI::Dicom::DcmFile->new( $self->dcm_path, $charset );
    }
    return $self->{dcm};
}

sub dataset {
    my $self = shift;

    return $self->dsi->dataset;
}

sub object {
    my $self = shift;
    my $idx  = shift || 0;

    my $obj_data;
    my $obj_uid;

    # support both numeric and uid variants
    if ( !exists( $self->{cache}->{$idx} ) && looks_like_number($idx) ) {
        $obj_data = $self->{images}->[$idx];

        $obj_uid = $obj_data->{imageuid};

        return $self->{cache}->{$obj_uid} if exists $self->{cache}->{$obj_uid};
    }
    else {
        $obj_uid = $idx;

        return $self->{cache}->{$obj_uid} if exists $self->{cache}->{$obj_uid};

        my $images_by_uid = $self->{images_by_uid};
        if ( !defined($images_by_uid) ) {
            $images_by_uid = {};

            # create additional hash by image uids to increase method performance
            foreach ( @{ $self->{images} } ) {
                $images_by_uid->{ $_->{imageuid} } = $_;
            }
            $self->{images_by_uid} = $images_by_uid;
        }
        $obj_data = $images_by_uid->{$obj_uid};
    }

    return undef unless defined $obj_uid && length $obj_uid && defined $obj_data;

    my $obj_class_uid = '';

    if ( exists( $obj_data->{sop} ) ) {
        $obj_class_uid = $obj_data->{sop};
    }
    my $obj_class_name = SOMI::Model::Document::load_class($obj_class_uid);

    my $obj = $obj_class_name->new( $self->{storage}, $self->{study_uid}, $obj_uid, $obj_data );

    $self->{cache}->{$obj_uid} = $obj;

    return $obj;
}

# get series size for ALL files (dicoms + dsi)
sub size {
    my $self = shift;

    return $self->{size} if exists $self->{size};

    my $size = 0;

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        my $path = $self->storage->object_dcm_path( $self->{study_uid}, $self->object_uid($i) );

        $size +=
          ( -s ( $path . '.dcm' ) || 0 ) + ( -s ( $path . '.dsi' ) || 0 );

        my $dsi_path = $self->storage->object_dsi_path( $self->{study_uid}, $self->object_uid($i) );

        if ( $dsi_path ne $path ) {
            $size +=
              ( -s ( $dsi_path . '.dcm' ) || 0 ) + ( -s ( $dsi_path . '.dsi' ) || 0 );
        }
    }

    $self->{size} = $size;

    return $size;
}

# get series size for dicom files in bytes
sub dicom_size {
    my $self = shift;

    return $self->{dicom_size} if exists $self->{dicom_size};

    my $size = 0;

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        my $path = $self->storage->object_dcm_path( $self->{study_uid}, $self->object_uid($i) );

        $size += ( ( -s ( $path . '.dcm' ) ) || 0 );
    }

    $self->{dicom_size} = $size;

    return $size;
}

# get calculated date/time of creation
sub created {
    my $self = shift;

    return $self->{created} if exists $self->{created};

    my $created = 0;

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        my $obj = $self->object($i);

        if ( $created == 0 || $created > $obj->created ) {
            $created = $obj->created;
        }
    }

    $self->{created} = $created;

    return $created;
}

# get series modality
sub modality {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0060 ) || '';
}

# get series institution name
sub institution {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0080 ) || '';
}

# get series station name
sub station {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x1010 ) || '';
}

# get series number
sub number {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0020, 0x0011 ) || '';
}

# get series description
sub description {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x103e );
}

# get body part examined
sub body_part_examined {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0018, 0x0015 ) || '';
}

1;
__END__

=head1 NAME
SOMI::Model::Series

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
