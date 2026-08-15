package SOMI::Config::Record;

use strict;
use warnings;

# create empty record
sub new {

    # constructor
    my $class = shift;

    my $self = { _record => undef };

    bless $self, ref($class) || $class;

    return $self;
}

# load constructor
sub load {
    my $class = shift;
    my $node  = shift;

    return undef unless $node;

    my $self = { _record => $node };

    bless $self, ref($class) || $class;

    return $self;
}

sub index {
    my $self = shift;
    return $self->{_record}->{id};
}

# get a record node value
sub get {
    my $self = shift;
    my $name = shift;

    return undef unless exists $self->{_record};

    return $self->{_record}->{value}->{$name};
}

sub find {
    my $self = shift;
    my $path = shift;

    return undef unless exists $self->{_record};

    return undef;
}

# set is not implemented
sub set {
    my $self = shift;

    return $self;
}

1;
__END__

=head1 NAME
SOMI::Config::Record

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
