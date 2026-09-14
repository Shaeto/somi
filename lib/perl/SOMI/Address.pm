package SOMI::Address;

use strict;
use warnings;

#### Class Methods ####

sub new {
    my $class = shift;
    my $url   = shift;

    my $self = { _url => $url };

    if ( $url =~ /^(\w+|\*)\:\/\/((?:[\w\-_\.]+|\*)(?:\:\d+|\:\*)?)(|\/.*)$/ ) {
        $self->{_scheme} = $1;

        my $hp   = $2;
        my $path = $3;

        if ( $hp =~ /([\w\-_\.]+|\*)\:(\d+|\*)/ ) {
            $self->{_host} = $1;
            $self->{_port} = $2;
        }
        else {
            $self->{_host} = $hp;
        }

        if ( length($path) ) {
            $self->{_path} = substr $path, 1;
        }
    }

    bless $self, $class;
    return $self;
}

sub scheme {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_scheme} = $value;
        return $self;
    }

    return $self->{_scheme} || '';
}

sub host {
    my $self  = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_host} = $value;
        return $self;
    }

    return $self->{_host} || '';
}

sub port {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_port} = $value;
        return $self;
    }

    return $self->{_port} || '';
}

sub path {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_path} = $value;
        return $self;
    }

    return $self->{_path} || '';
}

sub url {
    my $self = shift;

    return $self->{_url} if ( !exists( $self->{_scheme} ) );

    my $url_ = $self->scheme . '://';

    $url_ .= $self->host;

    my $port_ = $self->port;
    $url_ .= ':' . $port_ if length($port_);

    my $path_ = $self->path;
    $url_ .= '/' . $path_ if length($path_);

    return $url_;
}

sub secure {
    my $self = shift;

    my $s = $self->scheme;

    return 1 if 'https' eq $s;

    return 0;
}

1;
__END__

=head1 NAME
SOMI::Address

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
