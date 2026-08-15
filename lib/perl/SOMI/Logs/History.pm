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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
