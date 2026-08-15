package SOMI::Model::Group;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Utils::Config;

#### Class Methods ####

# empty object constructor
sub new {

    # constructor
    my $class = shift;

    my $self = {
        _baseDir      => SOMI::Const::GROUPS_PATH . '/',
        _groupname    => undef,
        _group        => undef,
        _groupchanged => undef
    };

    bless $self, ref($class) || $class;

    return $self;
}

sub read {
    my $class = shift;
    my $name  = shift;

    return undef unless defined $name && length($name);

    $class->{_groupchanged} = undef;
    $class->{_groupname}    = $name;
    $class->{_group}        = SOMI::Utils::Config->load( $class->{_baseDir} . "$name" . ".grp" );

    return $class;
}

sub get_group_list {
    return { Administrators => 1 };
}

sub get_type {
    'local';
}

sub get_name {
    'Administrators';
}

sub get_property {
    'not implemented';
}

sub get_groupRights {
    my $class = shift;

    return undef unless $class->{_group};

    return $class->{_group}->config();
}

sub update {
    1;
}

1;
__END__

=head1 NAME
SOMI::Model::Group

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
