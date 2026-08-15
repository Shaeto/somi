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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
