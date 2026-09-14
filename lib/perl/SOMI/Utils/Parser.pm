package SOMI::Utils::Parser;

use strict;
use warnings;

use vars qw(@ISA @EXPORT);

BEGIN {
    require Exporter;
    @ISA    = qw(Exporter);
    @EXPORT = qw(alist_to_hash);
}

# parse name1=value1|name2=value2|name3=value3|....
# where | is delimiter 1, = is delimiter 2
# return ref to hash

sub alist_to_hash {
    my $s  = shift;
    my $d1 = shift || '\|';
    my $d2 = shift || '\=';

    my $h = {};

    return $h unless $s;

    my @a = split( $d1, $s );

    foreach (@a) {
        my @b = split( $d2, $_ );
        next unless scalar(@b);

        my $n = scalar(@b);
        if ( $n == 1 ) {
            $h->{''} = $b[0];
        }
        else {
            $h->{ $b[0] } = $b[1];
        }
    }

    return $h;
}

1;
__END__

=head1 NAME
SOMI::Utils::Parser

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
