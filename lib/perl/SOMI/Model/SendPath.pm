package SOMI::Model::SendPath;
use strict;
use warnings;
use v5.10;

use SOMI::Dsi::Dataset;
use SOMI::Model::Send;

# represents manual send destination info

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # reference to SOMI::Model::Study
    my $study     = shift;
    my $send_path = shift;

    return undef
      unless $send_path && !$send_path->isLeaf();

    my $self = {
        study     => $study,
        send_path => $send_path,
        cache     => {}
    };

    bless $self, $class;
    return $self;
}

# get send destination AE Title
sub ae {
    my $self = shift;

    return $self->{send_path}->getStrValueDef( '', 'ae' );
}

# get send destination host name
sub host {
    my $self = shift;

    return $self->{send_path}->getStrValueDef( '', 'host' );
}

# get send destination port number
sub port {
    my $self = shift;

    return $self->{send_path}->getStrValueDef( '', 'port' );
}

# get send path UID
sub uid {
    my $self = shift;

    return $self->{send_path}->getName;
}

# get send path priority
sub priority {
    my $self = shift;

    return $self->{send_path}->getStrValueDef( 0, 'priority' );
}

# return array of manual sends uids made to this destination
sub uids {
    my $self = shift;

    return $self->{cache}->{uids} if exists $self->{cache}->{uids};

    my @uids = ();

    my $s   = $self->{send_path};
    my $n   = $s->cardStr();
    my $num = 0;

    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $node = $s->getStr($i);

        push @uids, $node->getName() if ( !$node->isLeaf() && substr( $node->getName, 0, 4 ) eq 'log ' );
    }

    $self->{cache}->{uids} = \@uids;

    return \@uids;
}

# return number of manual sends to this destination
sub num {
    my $self = shift;

    return scalar( @{ $self->uids } );
}

sub send {
    my $self = shift;
    my $idx  = shift || 0;

    return $self->{cache}->{$idx} if exists( $self->{cache}->{$idx} ) && defined( $self->{cache}->{$idx} );

    my $uids = $self->uids;
    my $log_uid;

    if ( substr( $idx, 0, 4 ) eq "log " ) {
        $log_uid = $idx;
    }
    else {
        return undef if $idx < 0 || $idx >= scalar( @{$uids} );
        $log_uid = $uids->[$idx];
    }

    my $s = SOMI::Model::Send->new( $self->{study}, $self->{send_path}->getStr($log_uid) );

    $self->{cache}->{$idx} = $s;

    return $s;
}

# ref to array containing all cids for this destination (path)
# [CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data send time ms ]
sub cids {
    my $self = shift;

    my @cids;
    my $num_sends = $self->num;

    for ( my $i = 0 ; $i < $num_sends ; $i++ ) {
        my $s = $self->send($i);
        if ( defined($s) ) {
            push @cids, @{ $s->cids };
        }
    }

    return \@cids;
}

1;
__END__

=head1 NAME
SOMI::Model::SendPath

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
