package SOMI::Workers::Worker::TestAlert2;

use strict;
use warnings;

use parent 'SOMI::Workers::Alert';

sub new {
    my $self = shift->SUPER::new(@_);
    $self->stash->{status_counter} = 0 unless exists $self->stash->{status_counter};
    return $self;
}

sub run {
    my $self = shift;
    my ( $config, $storages ) = @_;

    $self->stash->{status_counter} += 2;

    $self->log->warn( "i am " . __PACKAGE__ );

    return ( 2, 2.0 );
}

sub status {
    my $self = shift;

    return ( "Hello World " . $self->stash->{status_counter}, 1 );
}

1;
