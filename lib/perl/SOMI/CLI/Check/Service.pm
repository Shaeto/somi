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

    my @services = qw(dcmipcd dcmhl7d hl7routed somid dcmworkd httpd dcmauditd);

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
