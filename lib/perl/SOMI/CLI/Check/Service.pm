package SOMI::CLI::Check::Service;

# check status of most important services

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::File;
use SOMI::Utils::Execute;

sub priority {
    return 4;
}

sub group {
    return 'router';
}

sub description {
    return 'Service status';
}

sub run {
    my $self = shift;

    my @services = qw(somiipcd somid somiworkd somiadmind somiauditd httpd);

    foreach my $s (@services) {
        my ( $child_exit_status, $stdout_output, $stderr_output ) = SOMI::Utils::Execute::run("/usr/sbin/service $s status");

        # no ideas what does mean status 3 - service returns it for inactive services
        if ( $child_exit_status != 0 && $child_exit_status != 3 ) {
            $self->error( "$s status", "failed to check service $s status ($child_exit_status, $stderr_output)", 0 );
        }
        else {
            my ( $active, $pid );
            $active = $1 if $stdout_output =~ /Active:\s+([^\s]+)\s+/m;
            $pid    = $1 if $stdout_output =~ /Main PID:\s+(\d+)\s+/m;

            if ( $active ne 'active' || !-f "/proc/$pid/status" ) {
                $self->warn( "$s status", "service $s is inactive", 1 );
            }
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::Service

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
