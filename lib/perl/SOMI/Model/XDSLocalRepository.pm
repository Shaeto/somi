package SOMI::Model::XDSLocalRepository;

use strict;
use warnings;
use v5.10;

use XML::LibXML;
use SOMI::Const;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $uid   = shift;

    my $self = { xlrRepositoryUID => $uid };

    bless $self, $class;

    return $self;
}

sub load {

    # constructor: load xds source from LibXML node
    my $class = shift;
    my $node  = shift;

    return undef unless $node;

    my $self = {
        config           => $node,
        xlrRepositoryUID => $node->findvalue('xlrRepositoryUID')
    };

    bless $self, $class;

    return $self;
}

# load xds local source config from xml
sub config {
    my $self = shift;

    return $self->{config} if exists $self->{config} && $self->{config};

    my $x = XML::LibXML->new;
    return undef unless $x;

    my $d;
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . '/xdsLocalRepositoryTable.xml' ); };
    return undef unless $d;

    my $c = $d->findnodes( "//record[xlrRepositoryUID='" . $self->{xlrRepositoryUID} . "']" );

    return undef unless $c && $c->size() == 1;

    $c = $c->get_node(1);

    $self->{config} = $c;

    return $c;
}

sub xlrRepositoryUID {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrRepositoryUID');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrIndex {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xlrIndex');
    return 0 unless defined $n && length $n;

    return $n;
}

sub xlrEnabled {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xlrEnabled');
    return 0 unless defined $n && length $n;

    return $n eq 'true';
}

sub xlrName {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrName');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrStorageName {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrStorageName');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrDefaultAuthorPerson {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrDefaultAuthorPerson');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrDefaultAuthorRole {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrDefaultAuthorRole');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrDefaultAuthorInstitution {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrDefaultAuthorInstitution');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrDefaultAuthorSpecialty {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrDefaultAuthorSpecialty');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlrDescription {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlrDescription');
    return '' unless defined $n && length $n;

    return $n;
}

sub uid {
    my $self = shift;

    return $self->{xlrRepositoryUID};
}

1;
__END__

=head1 NAME
SOMI::Model::XDSLocalRepository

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
