package SOMI::Model::XDS;

use strict;
use warnings;
use v5.10;

use XML::LibXML;
use SOMI::Const;
use SOMI::Model::XDSLocalSource;
use SOMI::Model::XDSLocalRepository;
use SOMI::Model::XDSRemoteRegistry;

sub new {

    # constructor
    my $class = shift;

    my $self = {};

    bless $self, $class;

    return $self;
}

sub config {
    my $self = shift;
    my $name = shift;

    return $self->{"config_$name"} if exists $self->{"config_$name"} && defined( $self->{"config_$name"} );

    my $x = XML::LibXML->new;
    return undef unless $x;

    my $d;
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . "/$name.xml" ); };
    return undef unless $d;

    $self->{"config_$name"} = $d;

    return $d;
}

sub config_ls {
    shift->config('xdsLocalSourceTable');
}

sub config_lr {
    shift->config('xdsLocalRepositoryTable');
}

sub config_rr {
    shift->config('xdsRemoteRegistryTable');
}

# return number of xds local sources
sub num_ls {
    my $self = shift;

    my $config = $self->config_ls;
    return 0 unless defined($config);

    return $config->findvalue('count(//record)');
}

# return number of xds local repositories
sub num_lr {
    my $self = shift;

    my $config = $self->config_ls;
    return 0 unless defined($config);

    return $config->findvalue('count(//record)');
}

# return number of xds remote registries
sub num_rr {
    my $self = shift;

    my $config = $self->config_rr;
    return 0 unless defined($config);

    return $config->findvalue('count(//record)');
}

# get local source as class SOMI::Model::XDSLocalSource by index
sub ls {
    my $self  = shift;
    my $index = shift;

    my $c = $self->config_ls;
    return undef unless defined($c);

    my $n;

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{uid} ) ) {
            $n = $c->findnodes( '//record[xlsSourceUID=\'' . $index->{uid} . '\']' );
        }
        elsif ( exists( $index->{name} ) ) {
            $n = $c->findnodes( '//record[xlsName=\'' . $index->{name} . '\']' );
        }
        elsif ( exists( $index->{index} ) ) {
            $n = $c->findnodes( '//record[xlsIndex=' . $index->{index} . ']' );
        }
    }
    else {
        $n = $c->findnodes( '//record[' . ( $index + 1 ) . ']' );
    }

    return undef unless $n && $n->size() == 1;

    return SOMI::Model::XDSLocalSource->load( $n->get_node(1) );
}

# get local repository as class SOMI::Model::XDSLocalRepository by index
sub lr {
    my $self  = shift;
    my $index = shift;

    my $c = $self->config_lr;
    return undef unless defined($c);

    my $n;

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{uid} ) ) {
            $n = $c->findnodes( '//record[xlrRepositoryUID=\'' . $index->{uid} . '\']' );
        }
        elsif ( exists( $index->{name} ) ) {
            $n = $c->findnodes( '//record[xlrName=\'' . $index->{name} . '\']' );
        }
        elsif ( exists( $index->{index} ) ) {
            $n = $c->findnodes( '//record[xlrIndex=' . $index->{index} . ']' );
        }
    }
    else {
        $n = $c->findnodes( '//record[' . ( $index + 1 ) . ']' );
    }

    return undef unless $n && $n->size() == 1;

    return SOMI::Model::XDSLocalRepository->load( $n->get_node(1) );
}

# get remote registry as class SOMI::Model::XDSRemoteRegistry by index
sub rr {
    my $self  = shift;
    my $index = shift;

    my $c = $self->config_rr;
    return undef unless defined($c);

    my $n;

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{name} ) ) {
            $n = $c->findnodes( '//record[xrrName=\'' . $index->{name} . '\']' );
        }
        elsif ( exists( $index->{index} ) ) {
            $n = $c->findnodes( '//record[xrrIndex=' . $index->{index} . ']' );
        }
    }
    else {
        $n = $c->findnodes( '//record[' . ( $index + 1 ) . ']' );
    }

    return undef unless $n && $n->size() == 1;

    return SOMI::Model::XDSRemoteRegistry->load( $n->get_node(1) );
}

# return shared (for all storages) work path (temp folder)
sub work_path {
    return SOMI::Const::VAR_PATH . '/work';
}

1;
__END__

=head1 NAME
SOMI::Model::XDS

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
