package SOMI::Utils::Interface;

use strict;
use warnings;

use SOMI::Utils::Execute;

sub list_network_interfaces {
    my ( $child_exit_status, $stdout_output, $stderr_output ) =
      SOMI::Utils::Execute::run( [ '/bin/sh', '-c', 'LANG=C /sbin/ip addr' ] );
    my $out = `LANG=C /sbin/ip addr`;
    return [ 500, "Can't get the output of /sbin/ip addr: $stderr_output (exit=$child_exit_status)" ]
      unless $child_exit_status == 0;
    my @ifaces_txt = $out =~ /^\d: (.+?)(?=\z|^\d+:)/gms;
    return [ 500, "Can't find any interface from output of /sbin/ip addr, not even lo!" ]
      unless @ifaces_txt;
    my @ifaces;
    my $i = 0;
    for (@ifaces_txt) {
        $i++;
        if (/\A(lo):/) {
            push @ifaces, { dev => $1, mac => '', addr => '' };
        }
        else {
            my $iface = {};
            s!\A(\S+):!! or do {
                next;
            };
            $iface->{dev} = $1;
            m!^\s*inet (\S+?)(?:/\d+)?\s+.*scope\s+(?:global|link)!ms and do {
                $iface->{addr} = $1;
            };
            m!^\s*inet6 (\S+?)(?:/\d+)?\s+.*scope\s+(?:global|link)!ms and do {
                $iface->{addr6} = $1;
            };
            m!^\s*link/ether (\S+)!m and do {
                $iface->{mac} = $1;
            };
            push @ifaces, $iface;
        }
    }
    [ 200, "OK", \@ifaces ];
}

1;
__END__

=head1 NAME
SOMI::Utils::Interface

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
