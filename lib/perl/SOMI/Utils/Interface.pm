package SOMI::Utils::Interface;

use strict;
use warnings;

use IO::Interface::Simple;

sub list_network_interfaces {
    my @interfaces = IO::Interface::Simple->interfaces;

    my @ifaces;
    for my $if (@interfaces) {
        if ( $if->is_loopback ) {
            push @ifaces, { dev => $if->name, mac => '', addr => '' };
            next;
        }
        push @ifaces, { dev => $if->name, mac => $if->hwaddr, addr => $if->address };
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
