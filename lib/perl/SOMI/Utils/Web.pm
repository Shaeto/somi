package SOMI::Utils::Web;

use strict;
use warnings;

use SOMI::Hash;
use SOMI::Model::Storage;

use constant RS_BASE_URI => '/api';

sub get_rs_service_uri {
    my $storage = shift;

    return RS_BASE_URI . "/storages/$storage/rs" if defined($storage) && length($storage);

    return RS_BASE_URI . "/rs";
}

sub get_qidors_service_uri {
    my $storage = shift;

    return RS_BASE_URI . "/storages/$storage/rs";
}

sub get_study_retrieve_uri {
    my $storage   = shift;
    my $study_uid = shift;

    my $base = RS_BASE_URI . "/storages/$storage/rs/studies/$study_uid";

    return ( $base, [] );
}

sub get_series_retrieve_uri {
    my $storage    = shift;
    my $study_uid  = shift;
    my $series_uid = shift;

    my $base = RS_BASE_URI . "/storages/$storage/rs/studies/$study_uid/series/$series_uid";

    return ( $base, [] );
}

sub get_instance_retrieve_uri {
    my $storage    = shift;
    my $study_uid  = shift;
    my $series_uid = shift;
    my $inst_uid   = shift;
    my $frame_num  = shift;

    my $base = RS_BASE_URI . "/storages/$storage/rs/studies/$study_uid/series/$series_uid/instances/$inst_uid";

    $base .= "/frames/$frame_num" if defined $frame_num;

    return ( $base, [] );
}

sub get_bulk_retrieve_uri {
    my $dicom_path = shift;
    my $storage    = shift;
    my $study_uid  = shift;
    my $series_uid = shift;
    my $inst_uid   = shift;
    my $frame_num  = shift;

    my $base;
    my @params;

    # temporary disable, use internal redirect to WADO command line
    if (0) {
        $base = WADO_BASE_URI;

        @params = (
            'requestType', 'WADO',         'contentType', 'application/octet-stream',
            'storage',     $storage->name, 'studyUID',    $study_uid,
            'objectUID',   $inst_uid
        );

        push @params, ( 'path', $dicom_path ) if $dicom_path;

        push @params, ( 'frameNumber', $frame_num ) if $frame_num;
    }
    else {
        $base = RS_BASE_URI . "/storages/$storage/rs/studies/$study_uid/series/$series_uid/instances/$inst_uid";

        $base .= "/frames/$frame_num" if defined $frame_num;

        #        @params = ( 'storage', $storage->name, 'accept', 'multipart/related; type=application/octet-stream' );
        #        push @params, ( 'path', $dicom_path ) if $dicom_path;
    }

    return ( $base, \@params );
}

sub get_bulk_retrieve_file_uri {
    my $storage    = shift;
    my $study_uid  = shift;
    my $series_uid = shift;
    my $inst_uid   = shift;

    my $path = $storage->object_dcm_path( $study_uid, $inst_uid );

    return '' unless defined($path) && length($path);

    $path .= '.dcm' if defined($inst_uid);

    return $path;
}

1;
__END__

=head1 NAME
SOMI::Utils::Web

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
