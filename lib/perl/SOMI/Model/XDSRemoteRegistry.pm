package SOMI::Model::XDSRemoteRegistry;

use strict;
use warnings;
use v5.10;

use XML::LibXML;
use SOMI::Const;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    my $self = {};

    bless $self, $class;

    return $self;
}

sub load {

    # constructor: load xds registry from LibXML node
    my $class = shift;
    my $node  = shift;

    return undef unless $node;

    my $self = {
        xrrIndex => $node->findvalue('xrrIndex'),
        config   => $node
    };

    bless $self, $class;

    return $self;
}

# load xds remote registry config from xml
sub config {
    my $self = shift;

    return $self->{config} if exists $self->{config} && $self->{config};

    my $x = XML::LibXML->new;
    return undef unless $x;

    my $d;
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . '/xdsRemoteRegistryTable.xml' ); };
    return undef unless $d;

    my $c = $d->findnodes( "//record[xrrIndex='" . $self->{xrrIndex} . "']" );

    return undef unless $c && $c->size() == 1;

    $c = $c->get_node(1);

    $self->{config} = $c;

    return $c;
}

sub xlrIndex {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xrrIndex');
    return 0 unless defined $n && length $n;

    return $n;
}

sub xrrEnabled {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xrrEnabled');
    return 0 unless defined $n && length $n;

    return $n eq 'true';
}

sub xrrName {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xrrName');
    return '' unless defined $n && length $n;

    return $n;
}

sub xrrDocRegisterEndpoint {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xrrDocRegisterEndpoint');
    return '' unless defined $n && length $n;

    return $n;
}

sub xrrDocUpdateEndpoint {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xrrDocUpdateEndpoint');
    return '' unless defined $n && length $n;

    return $n;
}

sub xrrDescription {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xrrDescription');
    return '' unless defined $n && length $n;

    return $n;
}

sub index {
    my $self = shift;

    return $self->{xrrIndex};
}

1;
__END__

=head1 NAME
SOMI::Model::XDSRemoteRegistry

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
