package SOMI::Message::Request;

use Mojo::Base 'Mojo::Message::Request';

use List::Util qw(any);
use Mojo::Util qw(network_contains);

has [qw(original_remote_address)];

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);
}

sub cgi {
    my $self = shift;

    $self->parse( \%ENV );

    $self->remote_address( $ENV{REMOTE_ADDR} );

    binmode STDIN;
    my $len = $self->headers->content_length;
    until ( $self->is_finished ) {
        my $chunk = ( $len && $len < 131072 ) ? $len : 131072;
        last unless my $read = STDIN->read( my $buffer, $chunk, 0 );
        $self->parse($buffer);
        last if ( $len -= $read ) <= 0;
    }

    return $self;
}

sub mojo {
    my ( $self, $c ) = @_;
    my $mojo_req = $c->req;

    # Переносим состояние из уже распарсенного Mojo::Message::Request
    $self->method( $mojo_req->method );
    $self->url( $mojo_req->url );
    $self->version( $mojo_req->version );
    $self->headers( $mojo_req->headers );
    $self->content( $mojo_req->content );
    $self->reverse_proxy( $mojo_req->reverse_proxy );
    $self->trusted_proxies( $mojo_req->trusted_proxies );

    # Передаем IP из транзакции Mojolicious (сохранится в original_remote_address)
    $self->remote_address( $c->tx->remote_address );

    return $self;
}

sub cookie {
    my $self = shift;
    my $name = shift;

    for ( @{ $self->cookies } ) {
        return $_->value if $_->name eq $name;
    }
}

sub remote_address {
    my $self = shift;

    return $self->original_remote_address(@_) if @_;
    return $self->original_remote_address unless $self->reverse_proxy;

    # Reverse proxy
    my @addrs   = split /\s*,\s*/, ( $self->headers->header('X-Forwarded-For') // '' );
    my $trusted = $self->trusted_proxies;
    return @addrs ? $addrs[-1] : $self->original_remote_address unless @$trusted;

    push @addrs, $self->original_remote_address;
    for my $addr ( reverse @addrs ) {
        return $addr unless any { network_contains( $_, $addr ) } @$trusted;
    }
    return $addrs[0];
}

1;
__END__

=head1 NAME
SOMI::Message::Request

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
