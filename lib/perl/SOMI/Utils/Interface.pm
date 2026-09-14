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
