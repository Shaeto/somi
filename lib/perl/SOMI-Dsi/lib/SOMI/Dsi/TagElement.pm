package SOMI::Dsi::TagElement;

use SOMI::Dsi;    # bootstraps Dsi.xs
use Encode;

sub getValue {
    my $self   = shift;
    my $pos    = shift || -1;
    my $encode = shift || 0;

    my ( $v, $need_encode ) = $self->getValueRaw($pos);

    if ( $need_encode && $encode ) {
        $v = Encode::decode_utf8( $v, Encode::FB_PERLQQ );
    }

    return $v;
}

1;
__END__

=head1 NAME
SOMI::Dsi::TagElement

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
