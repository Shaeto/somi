package SOMI::Model::Storage;

use strict;
use warnings;
use v5.10;

use base 'SOMI::Model::StorageBase';

use XML::LibXML;
use SOMI::Hash;
use SOMI::Const;
use SOMI::Model::Study;

#### Class Methods ####

sub new {

    # constructor
    my $class  = shift;
    my $name   = shift;
    my $config = shift;

    $name = 'default' unless defined($name);

    my $baseDir = SOMI::Const::STORAGES_PATH . '/' . $name;
    my $dcmPath = ( defined($config) && $config->{'dataset-path'} )  ? $config->{'dataset-path'}  : $baseDir . '/studiesh';
    my $dsiPath = ( defined($config) && $config->{'metadata-path'} ) ? $config->{'metadata-path'} : $baseDir . '/studiesh';

    my $self = {
        _baseDir => $baseDir,
        _dcmPath => $dcmPath,
        _dsiPath => $dsiPath,
        _config  => $config,
        name     => $name
    };

    bless $self, $class;

    return $self;
}

sub name {
    my $self = shift;

    return $self->{name};
}

sub is_study_exists {
    my $self = shift;
    my $uid  = shift;

    return 0 unless defined $uid && length $uid;

    my $path = $self->dcm_path . '/' . sprintf( "%03d", SuperFastHash($uid) % 512 ) . '/' . SOMI::Dicom::uidToFileName($uid);

    return 1 if ( -d $path );

    # for compatibility with old versions
    $path = $self->basedir . '/studies/' . SOMI::Dicom::uidToFileName($uid);

    return ( -d $path );
}

# returns list (ARRAY) of storage studies
# really slow now
sub studies {
    my $self = shift;

    my $studies = [];

    my $path = $self->basedir . '/studies';
    if ( opendir( my $dh, $path ) ) {
        while ( ( my $f = readdir $dh ) ) {
            next unless $f ne '.' && $f ne '..' && -d ( $path . '/' . $f );
            push @{$studies}, SOMI::Dicom::fileNameToUid($f);
        }
        closedir $dh;
    }

    $path = $self->basedir . '/studiesh';
    if ( opendir( my $dh, $path ) ) {
        while ( ( my $f = readdir $dh ) ) {
            next unless $f ne '.' && $f ne '..' && -d ( $path . '/' . $f );
            my $hpath = $path . '/' . $f;
            if ( opendir( my $dhh, $hpath ) ) {
                while ( ( my $fh = readdir $dhh ) ) {
                    next unless $fh ne '.' && $fh ne '..' && -d ( $hpath . '/' . $fh );
                    push @{$studies}, SOMI::Dicom::fileNameToUid($fh);
                }
                closedir $dhh;
            }
        }
        closedir $dh;
    }

    return $studies;
}

# get path to object meta data (.dsi file)
sub object_dsi_path {
    my $self       = shift;
    my $study_uid  = shift;
    my $object_uid = shift;

    my $dsi_path = $self->dsi_path;

    return $dsi_path unless defined $study_uid && length $study_uid;

    my $study_path =
      $dsi_path . '/' . sprintf( "%03d", SuperFastHash($study_uid) % 512 ) . '/' . SOMI::Dicom::uidToFileName($study_uid);

    if ( !-d $study_path ) {

        # check may be dsi is still in the dicom folder
        my $dcm_study_path = $self->object_dcm_path($study_uid);
        if ( -d $dcm_study_path ) {
            $study_path = $dcm_study_path;
        }
    }

    return $study_path unless defined $object_uid && length $object_uid;
    return $study_path . '/' . SOMI::Dicom::uidToFileName($object_uid);
}

# get path to dicom object (dataset)
sub object_dcm_path {
    my $self       = shift;
    my $study_uid  = shift;
    my $object_uid = shift;

    my $dcm_path = $self->dcm_path;

    return $dcm_path unless defined $study_uid && length $study_uid;

    my $study_path =
      $dcm_path . '/' . sprintf( "%03d", SuperFastHash($study_uid) % 512 ) . '/' . SOMI::Dicom::uidToFileName($study_uid);

    if ( !-d $study_path ) {

        # for compatibility with old routers
        $study_path = $self->basedir . '/studies/' . SOMI::Dicom::uidToFileName($study_uid);
    }

    return $study_path unless defined $object_uid && length $object_uid;
    return $study_path . '/' . SOMI::Dicom::uidToFileName($object_uid);
}

# calculates and returns path to hl7 message including file name and extension
sub hl7_path {
    my $self    = shift;
    my $hl7_uid = shift;

    my $basedir = $self->basedir;

    return $basedir unless defined $hl7_uid && length $hl7_uid;
    my $hl7_path = $basedir . '/hl7/' . sprintf( "%03d", SuperFastHash($hl7_uid) % 512 );

    return $hl7_path . '/' . SOMI::Dicom::uidToFileName($hl7_uid) . '.hl7';
}

# delete study by uid
sub delete_study {
    my $self = shift;
    my $uid  = shift;

    return 0 unless defined $uid && length $uid;

    return 0 unless $self->is_study_exists($uid);

    my $cmd =
        "/usr/bin/dcmipc --recipient DCMENGINE --sender PID-$$ --new-event DICOM-REMOVE-STUDY --event-param \"storage="
      . $self->name()
      . "\" --event-param \"study="
      . SOMI::Dicom::uidToFileName($uid)
      . "\" DELETE";

    my $r = system("$cmd > /dev/null 2>&1");

    return $r == 0 ? 1 : 0;
}

1;
__END__

=head1 NAME
SOMI::Model::Storage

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
