package SOMI::Model::Routes;
use strict;
use warnings;
use v5.10;

use SOMI::Dsi::Dataset;
use SOMI::Model::Route;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # reference to SOMI::Model::Study
    my $study  = shift;
    my $routes = shift;

    return undef
      unless $routes && !$routes->isLeaf();

    my $self = {
        study  => $study,
        routes => $routes,
        cache  => {}
    };

    bless $self, $class;
    return $self;
}

sub num {
    my $self = shift;

    return $self->{routes}->cardStr();
}

sub route {
    my $self = shift;

    # can be number or route path uid (string)
    my $idx = shift || 0;

    return $self->{cache}->{$idx} if exists( $self->{cache}->{$idx} ) && defined( $self->{cache}->{$idx} );

    my $r = SOMI::Model::Route->new( $self->{study}, $self->{routes}->getStr($idx) );

    $self->{cache}->{$idx} = $r;

    return $r;
}

# ref to array containing all cids for all destinations
# [CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data send time ms ]
sub cids {
    my $self = shift;

    my @cids;
    my $num_routes = $self->num;

    for ( my $i = 0 ; $i < $num_routes ; $i++ ) {
        my $r = $self->route($i);
        if ( defined($r) ) {
            push @cids, @{ $r->cids };
        }
    }

    return \@cids;
}

1;
__END__

=head1 NAME
SOMI::Model::Routes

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
