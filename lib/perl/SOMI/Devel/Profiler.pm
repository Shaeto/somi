package SOMI::Devel::Profiler;

use strict;
use warnings;

use Time::HiRes;
use POSIX qw(strftime floor);

#### Class Methods ####

sub new {
    my $class = shift;

    my $self = {
        _started => Time::HiRes::time(),
        _events  => {}
    };

    bless $self, $class;
    return $self;
}

sub did {
    my $self = shift;
    my $p1   = shift;
    my $p2   = shift;

    my ( $mark, $event );

    return 0 unless defined($p1);

    if ( defined($p2) ) {
        $mark  = $p1;
        $event = $p2;
    }
    else {
        $mark  = '';
        $event = $p1;
    }

    if ( exists( $self->{_events}->{$mark} ) ) {
        push @{ $self->{_events}->{$mark} }, $event, Time::HiRes::time();
    }
    else {
        $self->{_events}->{$mark} = [ $event, Time::HiRes::time() ];
    }
    return 1;
}

sub mark {
    my $self = shift;
    my $mark = shift;

    return 0 unless defined($mark);

    return 0 if exists( $self->{_events}->{$mark} );

    $self->{_events}->{$mark} = [ '_',, Time::HiRes::time() ];

    return 1;
}

sub logline {
    my $self = shift;

    my $started = $self->{_started};
    my $s       = strftime( '%H:%M:%S', localtime( floor($started) ) ) . sprintf( '%.4f', $started - floor($started) );

    foreach my $k (
        sort {
            return 1 unless scalar( @{ $self->{_events}->{$a} } ) && scalar( @{ $self->{_events}->{$b} } );
            $self->{_events}->{$a}->[1] <=> $self->{_events}->{$b}->[1]
        } keys %{ $self->{_events} }
      )
    {
        my $a = $self->{_events}->{$k};
        my $s2;
        my $t = $started;

        for ( my $i = 0 ; $i < scalar( @{$a} ) ; $i += 2 ) {
            my $n = $a->[ $i + 0 ];
            next unless defined($n);

            my $d = $a->[ $i + 1 ] - $t;

            $n = "$n" if ($k);
            $s2 .= ', ' if length($s2);
            $s2 .= sprintf( '%s=%f', $n, $d );

            $t = $a->[ $i + 1 ];
        }

        if ($s2) {
            $s .= ', '     if length($s);
            $s .= "$k\:\:" if length($k);
            $s .= "{ $s2 }";
        }
    }

    return $s;
}

1;
__END__

=head1 NAME
SOMI::Devel::Profiler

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
