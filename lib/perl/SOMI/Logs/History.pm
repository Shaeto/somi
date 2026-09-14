package SOMI::Logs::History;

use strict;
use warnings;

use parent 'SOMI::Logs::Files';

#### Constants     ####

use constant LEVEL_UNKNOWN => 0;
use constant LEVEL_AUDIT   => 1;
use constant LEVEL_ERROR   => 3;
use constant LEVEL_WARNING => 4;
use constant LEVEL_NOTICE  => 5;
use constant LEVEL_INFO    => 6;
use constant LEVEL_DEBUG   => 7;

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);

    return undef unless defined $self;

    $self->{_events} = {};

    return $self;
}

sub on {
    my $self    = shift;
    my $name    = shift;
    my $handler = shift;

    if ( !defined($handler) ) {
        return exists( $self->{_events}->{$name} ) ? $self->{_events}->{$name} : undef;
    }
    $self->{_events}->{$name} = $handler;

    return $self;
}

sub level_name {
    my $self   = shift;
    my $nlevel = shift || LEVEL_UNKNOWN;

    if ( $nlevel == LEVEL_WARNING ) {
        return 'warning';
    }
    elsif ( $nlevel == LEVEL_DEBUG ) {
        return 'debug';
    }
    elsif ( $nlevel == LEVEL_ERROR ) {
        return 'error';
    }
    elsif ( $nlevel == LEVEL_INFO ) {
        return 'info';
    }
    elsif ( $nlevel == LEVEL_NOTICE ) {
        return 'notice';
    }
    elsif ( $nlevel == LEVEL_AUDIT ) {
        return 'audit';
    }
    return 'unknown';
}

sub stat {
    my $self      = shift;
    my $tick_len  = shift || ( 5 * 60 );
    my $normalize = shift || 0;

    my %ticks;

    $self->messages(
        {
            on_message => sub {
                my $lvl = $_[0]->{lvl} || SOMI::Logs::History::LEVEL_UNKNOWN;
                my $ts  = int( $_[0]->{t} / ( $tick_len * 1000 ) ) * $tick_len;

                if ( exists( $ticks{$ts} ) ) {
                    my $a = $ticks{$ts};
                    if ( !exists( $a->{$lvl} ) ) {
                        $a->{$lvl} = 1;
                    }
                    else {
                        $a->{$lvl}++;
                    }
                }
                else {
                    $ticks{$ts} = { $lvl => 1 };
                }

                # return zero to skip result array filling
                return 0;
            }
        }
    );

    if ($normalize) {
        while ( my ( $ts, $counters ) = each(%ticks) ) {
            foreach my $key ( keys %{$counters} ) {
                $counters->{ $self->level_name($key) } = delete $counters->{$key};
            }
        }
    }

    return \%ticks;
}

1;
__END__

=head1 NAME
SOMI::Logs::History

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
