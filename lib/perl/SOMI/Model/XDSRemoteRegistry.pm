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
