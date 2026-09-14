package SOMI::Utils::Stash;

use strict;
use warnings;

use JSON;
use Carp;

sub whowasi { ( caller(1) )[3] . '()' }
my $DEBUG = 0;
sub debug { $DEBUG = @_ ? shift : 1 }

use Data::Dumper;

sub TIEHASH {
    my $self   = shift;
    my $source = shift;

    croak "usage: @{[&whowasi]} [JSON FILE PATH/HASH]" unless defined $source;

    my $node = {
        LIST  => {},
        DIRTY => 0
    };

    my $data = {};

    if ( ref($source) eq 'HASH' ) {
        $data = $source;
    }
    elsif ( defined($source) ) {
        if ( -s $source ) {
            local $/ = undef;
            open( my $fh, '<', $source ) || croak "@{[&whowasi]}: can't open stash json $source: $!";
            my $json_text = <$fh>;
            close $fh;
            my $perl_scalar;

            eval { $data = decode_json($json_text); };

            croak "@{[&whowasi]}: can't parse stash json $source!" unless defined $data && ref($data) eq 'HASH';
        }

        $node->{PATH} = $source;
    }

    if ( ref($data) eq 'HASH' ) {

        while ( my ( $key, $value ) = each %{$data} ) {
            if ( ref($value) eq 'HASH' ) {
                my %v;
                tie %v, 'SOMI::Utils::Stash', $value;
                $data->{$key} = \%v;
            }
            else {
                $data->{$key} = $value;
            }
            $node->{LIST} = $data;
        }
    }

    return bless $node, $self;
}

sub FETCH {
    carp &whowasi if $DEBUG;
    my $self = shift;
    my $key  = shift;

    return $self->{LIST}->{$key};
}

sub STORE {
    carp &whowasi if $DEBUG;
    my $self  = shift;
    my $key   = shift;
    my $value = shift;

    $self->{DIRTY} = 1;

    if ( ref($value) eq 'HASH' and not tied %$value ) {
        my %v;
        tie %v, ref($self), $value;
        $self->{LIST}->{$key} = \%v;
    }
    else {
        $self->{LIST}->{$key} = $value;
    }
}

sub DELETE {
    carp &whowasi if $DEBUG;
    my $self = shift;
    my $key  = shift;

    $self->{DIRTY} = 1;
    delete $self->{LIST}->{$key};
}

sub EXISTS {
    carp &whowasi if $DEBUG;
    my $self = shift;
    my $key  = shift;

    return exists $self->{LIST}->{$key};
}

sub FIRSTKEY {
    carp &whowasi if $DEBUG;
    my $self = shift;
    my $a    = keys %{ $self->{LIST} };    # reset each() iterator
    each %{ $self->{LIST} };
}

sub NEXTKEY {
    carp &whowasi if $DEBUG;
    my $self = shift;
    return each %{ $self->{LIST} };
}

sub CLEAR {
    carp &whowasi if $DEBUG;
    my $self = shift;

    $self->{DIRTY} = 1;
    $self->{LIST}  = {};
}

sub dirty {
    my $self = shift;

    return 1 if $self->{DIRTY};

    while ( my ( $key, $value ) = each %{ $self->{LIST} } ) {
        if ( ref($value) eq 'HASH' && tied(%$value) ) {
            return 1 if tied(%$value)->dirty;
        }
    }
    return 0;
}

sub flush {
    my $self = shift;
    carp &whowasi if $DEBUG;
    if ( $self->dirty ) {
        if ( defined( $self->{PATH} ) && length( $self->{PATH} ) ) {
            my $json_text = to_json( $self->{LIST} );
            open( my $fh, '>', $self->{PATH} ) || croak "@{[&whowasi]}: can't open stash json " . $self->{PATH} . ": $!";
            print $fh $json_text;
            close($fh);
            $self->{DIRTY} = 0;
        }
    }
}

sub DESTROY {
    my $self = shift;

    $self->flush;
}

sub UNTIE {
    my $self = shift;

    $self->flush;
}

1;
__END__

=head1 NAME
SOMI::Utils::Stash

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
