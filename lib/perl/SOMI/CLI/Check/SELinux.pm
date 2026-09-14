package SOMI::CLI::Check::SELinux;

# check selinux active status

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::File;
use SOMI::Utils::Execute;

sub priority {
    return 3;
}

sub group {
    return 'system';
}

sub description {
    return 'SE Linux status';
}

sub run {
    my $self = shift;

    if ( !-d "/sys/fs/selinux" ) {
        $self->info( 'selinux status', 'SELinux is not installed' );
    }
    else {
        if ( !-f '/usr/sbin/getenforce' ) {
            $self->error( 'selinux status', 'unable not find getenforce utility' );
        }
        else {
            my ( $child_exit_status, $stdout_output, $stderr_output ) = SOMI::Utils::Execute::run('/usr/sbin/getenforce');

            if ( $child_exit_status == 0 && $stdout_output eq 'Enforcing' ) {
                $self->error( 'selinux status', 'selinux is enforced, router currently can\'t work in this mode', 1 );
            }
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SELinux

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
