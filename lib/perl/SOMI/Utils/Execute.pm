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
