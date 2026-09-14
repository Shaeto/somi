package SOMI::CLI::Check::SysLogSize;

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use File::Find;
use SOMI::Const;
use SOMI::Utils::Units;
use SOMI::Utils::Execute;

sub priority {
    return 5;
}

sub group {
    return 'log';
}

sub description {
    return 'system and somi log files';
}

sub run {
    my $self = shift;

    # calculate files and sizes
    my ( $log_num, $log_size, $other_num, $other_size ) = ( 0, 0, 0, 0 );
    find(
        {
            wanted => sub {
                if (/\.log$/) {
                    $log_num++;
                    $log_size += -s;
                    $self->info( SOMI::Const::LOG_PATH . '/' . $_, SOMI::Utils::Units::formatSize(-s) );
                }
                else { $other_num++; $other_size += -s }
            }
        },
        SOMI::Const::LOG_PATH
    );
    $self->info( 'other', SOMI::Utils::Units::formatSize($other_size) );
    $self->info( 'total', SOMI::Utils::Units::formatSize( $other_size + $log_size ) );

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SysLogSize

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
