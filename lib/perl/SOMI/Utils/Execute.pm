package SOMI::Utils::Execute;

use strict;
use warnings;

use IO::Select;
use IPC::Open3;
use Symbol 'gensym';

# execute applicate and returns exit code + stdout and stderr outputs
# second parameter is timeout in seconds (optional)
sub run {
    my $cmd     = shift;
    my $timeout = shift || 1000000;

    my ( $cmd_in, $cmd_out, $cmd_err );
    $cmd_err = gensym;

    my $pid;

    if ( ref($cmd) eq 'ARRAY' ) {
        $pid = open3( $cmd_in, $cmd_out, $cmd_err = gensym, @{$cmd} );
    }
    else {
        $pid = open3( $cmd_in, $cmd_out, $cmd_err = gensym, $cmd );
    }

    return ( undef, "", "failed to execute \"$cmd\", $!" ) unless defined($pid);

    close($cmd_in);

    my $select        = IO::Select->new( $cmd_out, $cmd_err );
    my $stdout_output = '';
    my $stderr_output = '';

    while ( my @ready = $select->can_read($timeout) ) {
        foreach my $handle (@ready) {
            if ( sysread( $handle, my $buf, 4096 ) ) {
                if ( $handle == $cmd_out ) {
                    $stdout_output .= $buf;
                }
                else {
                    $stderr_output .= $buf;
                }
            }
            else {
                # EOF or error
                $select->remove($handle);
            }
        }
    }
    if ( $select->count ) {
        kill( 'TERM', $pid );
        return ( undef, "", "command \"$cmd\" is timed out [$timeout]" );
    }

    close($cmd_out);
    close($cmd_err);

    waitpid( $pid, 0 );
    my $child_exit_status = $? >> 8;

    return ( $child_exit_status, $stdout_output, $stderr_output );
}

1;
__END__

=head1 NAME
SOMI::Utils::Execute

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
