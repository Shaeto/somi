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
