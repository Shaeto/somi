package SOMI::HL7::Address;

use strict;
use warnings;

use parent 'SOMI::Address';

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

sub url {
    my $self = shift;

    return $self->{_url} if ( !exists( $self->{_scheme} ) );

    my $url_ = $self->scheme . '://';

    $url_ .= $self->host;

    my $port_ = $self->port;
    $url_ .= ':' . $port_ if length($port_);

    return $url_;
}

sub secure {
    my $self = shift;

    return 1 if $self->SUPER::secure;

    my $s = $self->scheme;

    return 1 if 'hl7s' eq $s;

    return 0;
}

1;
__END__

=head1 NAME
SOMI::HL7::Address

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
