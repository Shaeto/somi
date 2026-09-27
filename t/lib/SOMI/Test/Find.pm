package SOMI::Test::Find;

use strict;
use warnings;

use File::Find;
use SOMI::Dicom::DcmFile;

# класс поиска файлов тестовых данных

#### Class Methods ####

sub new {
    my $class  = shift;
    my $params = $_[0] // {};

    my $self = {};

    bless $self, ref $class || $class;
    return $self;
}

sub find_studies {
    my $self = shift;
    my $dirs = shift;

    my $res = {};

    my @directories;
    if ( ref($dirs) eq 'ARRAY' ) {
        push @directories, @$dirs;
    }
    else {
        push @directories, $dirs;
    }

    my $dcm = SOMI::Dicom::DcmFile->new;

    find(
        sub {
            my $file_name = $File::Find::name;

            if ( -f $file_name ) {
                if ( $dcm->open($file_name) ) {
                    my $study_uid    = $dcm->getValueDef( '', 0x0020, 0x000d );
                    my $instance_uid = $dcm->getValueDef( '', 0x0008, 0x0018 );
                    if ( defined($study_uid) && length($study_uid) ) {
                        $res->{$study_uid} = { objects => {} } unless exists $res->{$study_uid};
                        $res->{$study_uid}->{objects}->{$instance_uid} = $file_name;
                    }
                    $dcm->close();
                }
            }
        },
        @directories
    );
    return $res;
}

1;
__END__

=head1 NAME
SOMI::Test::Find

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
