package SOMI::Config::Table;

use strict;
use warnings;

#### Class Methods ####
sub new {

    # constructor
    my $class = shift;

    my $self = { _records => [] };
    bless $self, ref($class) || $class;

    return $self;
}

sub DESTROY {

    # destructor
}

sub load {
    my $class   = shift;
    my $name    = shift;
    my $records = shift // [];

    return undef unless defined $name && length $name;

    my $self = {
        _name    => $name,
        _records => $records
    };

    bless $self, ref($class) || $class;

    return $self;
}

# get number of <record> nodes
sub num {
    my $self = shift;

    return 0 unless exists $self->{_records};

    return scalar( @{ $self->{_records} } );
}

# records iterator
sub each {
    my $self = shift;
    my $proc = shift;    # subroutine

    foreach ( @{ $self->{_records} } ) {
        last unless $proc->($_);
    }
    return $self;
}

# get <record> node by position
sub rec {
    my $self = shift;
    my $pos  = shift;

    return undef unless exists $self->{_records};

    return undef if $pos < 0 || $pos >= scalar( @{ $self->{_records} } );

    # The node position in XPath is based at 1, not 0
    my $n = $self->{_records}->[$pos];

    return undef unless defined $n;

    return SOMI::Config::Record->load($n);
}

1;
__END__

=head1 NAME
SOMI::Config::Table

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
