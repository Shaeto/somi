package SOMI::Test::Storage;

use strict;
use warnings;

use SOMI::Model::Storage;

sub get_first_avail_study {
    my $name       = shift || 'default';
    my $compressed = shift || 0;

    my $storage = SOMI::Model::Storage->new($name);

    return undef unless $storage;

    my $studies = $storage->studies;

    return undef unless scalar $studies;

    for my $suid ( @{$studies} ) {
        my $study = $storage->study($suid);

        if ( $study && $study->num_objects ) {
            my $xfr = $study->object_by_idx(0)->xfr;

            return $study
              if $study
              && ( !$compressed
                || ( $xfr ne '1.2.840.10008.1.2' && $xfr ne '1.2.840.10008.1.2.1' && $xfr ne '1.2.840.10008.1.2.2' ) );
        }
    }
    return undef;
}

sub get_first_study_with_only_one_image {
    my $name       = shift || 'default';
    my $compressed = shift || 0;

    my $storage = SOMI::Model::Storage->new($name);

    return undef unless $storage;

    my $studies = $storage->studies;

    return undef unless scalar $studies;

    for my $suid ( @{$studies} ) {
        my $study = $storage->study($suid);

        if ( $study && $study->num_objects ) {
            my $xfr = $study->object_by_idx(0)->xfr;

            return $study
              if $study->num_objects == 1
              && ( !$compressed
                || ( $xfr ne '1.2.840.10008.1.2' && $xfr ne '1.2.840.10008.1.2.1' && $xfr ne '1.2.840.10008.1.2.2' ) );
        }
    }

    return undef;
}

sub get_first_study_with_a_few_images {
    my $name       = shift || 'default';
    my $compressed = shift || 0;

    my $storage = SOMI::Model::Storage->new($name);

    return undef unless $storage;

    my $studies = $storage->studies;

    return undef unless scalar $studies;

    for my $suid ( @{$studies} ) {
        my $study = $storage->study($suid);

        if ( $study && $study->num_objects ) {
            my $xfr = $study->object_by_idx(0)->xfr;

            return $study
              if $study->num_objects > 1
              && ( !$compressed
                || ( $xfr ne '1.2.840.10008.1.2' && $xfr ne '1.2.840.10008.1.2.1' && $xfr ne '1.2.840.10008.1.2.2' ) );
        }
    }

    return undef;
}

1;
__END__

=head1 NAME
SOMI::Test::Storage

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
