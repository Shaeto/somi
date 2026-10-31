package SOMI::Model::Storages;
use strict;
use warnings;
use v5.10;

our ( @ISA, @EXPORT_OK );

BEGIN {
    require Exporter;
    @ISA       = qw(Exporter);
    @EXPORT_OK = qw(load_storage);
}

use SOMI::Const;
use SOMI::Model::Storage;
use SOMI::Model::Router;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    my $self = { storages => undef };

    bless $self, $class;

    return undef unless $self->config;

    return $self;
}

sub somi {
    my $self = shift;

    return SOMI::Model::Router->new( { scopes => ['somi.write'] } );
}

# load storages from storageTable
sub config {
    my $self = shift;

    return $self->{storages} if exists $self->{storages} && $self->{storages};

    my $x = $self->somi->config;
    return undef unless defined($x);

    my ($entries, $cond) = $x->get_table('storageTable');
    return undef unless defined($entries) && ref($entries) eq 'ARRAY';

    $self->{storages} = $entries;

    return $entries;
}

# write storages config to the xml file
sub write_config {
    my $self     = shift;

    my $x = $self->config;

    return 0 unless $x;

    # $x->toFile( $filename, 0 );

    return 1;
}

# get number of storages
sub num {
    my $self = shift;

    my $c = $self->config;
    return 0 unless defined($c);

    return scalar(@$c);
}

# load storage by name
sub load_storage {
    my $name = shift;

    $name = 'default' unless defined($name);

    my $c = SOMI::Model::Storages->new->config;
    return undef unless defined($c);

    foreach my $entry (@$c) {
        my ( $index, $node ) = ($entry->{ id }, $entry->{ value });
        if ( $node->{name} eq $name) {
            return SOMI::Model::Storage->new( $name, $node );
        }
    }
    return undef;
}

# get storage class SOMI::Model::Storage by index
sub storage {
    my $self  = shift;
    my $index = shift;

    my $c = $self->config;
    return undef unless defined($c);

    return undef unless $index < scalar(@$c);

    my ( $id, $node ) = ($c->[ $index ]->{ id }, $c->[ $index ]->{ value });

    return SOMI::Model::Storage->new( $node->{name}, $node );
}

# return shared (for all storages) work path (temp folder)
sub work_path {
    return SOMI::Const::VAR_PATH . '/work';
}

1;
__END__

=head1 NAME
SOMI::Model::Storages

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
