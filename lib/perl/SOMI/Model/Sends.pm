package SOMI::Model::Sends;
use strict;
use warnings;
use v5.10;

use SOMI::Dsi::Dataset;
use SOMI::Model::SendPath;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # reference to SOMI::Model::Study
    my $study = shift;
    my $sends = shift;

    # sends can be empty, handle this situation
    return undef
      if $sends && $sends->isLeaf();

    my $self = {
        study => $study,
        sends => $sends,
        cache => {}
    };

    bless $self, $class;
    return $self;
}

# return number of send destinations
sub num {
    my $self = shift;

    return 0 unless $self->{sends};

    return $self->{sends}->cardStr();
}

# get manual send destination by index
sub send_path {
    my $self = shift;

    # can be number or send path uid (string)
    my $idx = shift;

    return undef unless $self->{sends};

    return $self->{cache}->{$idx} if exists( $self->{cache}->{$idx} ) && defined( $self->{cache}->{$idx} );

    my $s = SOMI::Model::SendPath->new( $self->{study}, $self->{sends}->getStr($idx) );

    $self->{cache}->{$idx} = $s;

    return $s;
}

# ref to array containing all cids for all destinations
# [CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data send time ms ]
sub cids {
    my $self = shift;

    my @cids;
    my $num_sends = $self->num;

    for ( my $i = 0 ; $i < $num_sends ; $i++ ) {
        my $s = $self->send_path($i);
        if ( defined($s) ) {
            push @cids, @{ $s->cids };
        }
    }

    return \@cids;
}

1;
__END__

=head1 NAME
SOMI::Model::Sends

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
