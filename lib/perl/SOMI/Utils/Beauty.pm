package SOMI::Utils::Beauty;
use strict;
use warnings;

sub name {
    my $name = lc( shift || '' );

    return '' unless $name;

    $name =~ s/\^/ /g;
    $name =~ s/\s{2,}/ /g;
    $name =~ s/^\s+//;
    $name =~ s/\s+$//;

    my $upchar = 1;

    for ( my $i = 0 ; $i < length($name) ; $i++ ) {
        if ($upchar) {
            substr( $name, $i, 1 ) = uc( substr( $name, $i, 1 ) );
            $upchar = 0;
        }
        else {
            if ( substr( $name, $i, 1 ) =~ /\s+/ ) {
                $upchar = 1;
            }
        }
    }

    return $name;
}

1;
__END__

=head1 NAME
SOMI::Utils::Beauty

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
