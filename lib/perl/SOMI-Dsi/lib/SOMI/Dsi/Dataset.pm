package SOMI::Dsi::Dataset;
use SOMI::Dsi;    # bootstraps Dsi.xs

sub getValueDef {
    my $self   = shift;
    my $params = shift;

    my $e = $self->get(@_);

    my ( $def, $pos, $encode );
    if ( ref($params) eq 'HASH' ) {
        $def    = $params->{'def'};
        $encode = $params->{'encode'} || 0;
        $pos    = $params->{'pos'}    || -1;
    }
    else {
        # old style scalar def
        $def    = $params;
        $encode = 0;
        $pos    = -1;
    }

    return $def unless $e;

    my $v = $e->getValue( $pos, $encode );

    return $def unless $v;

    return $v;
}

sub getStrValueDef {
    my $self = shift;
    my $def  = shift;

    my $e = $self->getStr(@_);

    return $def unless $e;

    my $v = $e->getValue;

    return $def unless $v;

    return $v;
}

1;
__END__

=head1 NAME
SOMI::Dsi::Dataset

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
