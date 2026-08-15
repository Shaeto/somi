package SOMI::Model::XDSLocalSource;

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

    my $self = { xlsSourceUID => $uid };

    bless $self, $class;

    return $self;
}

sub load {

    # constructor: load xds source from LibXML node
    my $class = shift;
    my $node  = shift;

    return undef unless $node;

    my $self = {
        config       => $node,
        xlsSourceUID => $node->findvalue('xlsSourceUID')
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
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . '/xdsLocalSourceTable.xml' ); };
    return undef unless $d;

    my $c = $d->findnodes( "//record[xlsSourceUID='" . $self->{xlsSourceUID} . "']" );

    return undef unless $c && $c->size() == 1;

    $c = $c->get_node(1);

    $self->{config} = $c;

    return $c;
}

sub xlsSourceUID {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsSourceUID');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsIndex {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xlsIndex');
    return 0 unless defined $n && length $n;

    return $n;
}

sub xlsName {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsName');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsEnabled {
    my $self = shift;

    my $c = $self->config;
    return 0 unless $c;
    my $n = $c->findvalue('xlsEnabled');
    return 0 unless defined $n && length $n;

    return $n eq 'true';
}

sub xlsDestRepositoryUID {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDestRepositoryUID');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsAAUniversalID {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsAAUniversalID');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsAAUniversalIDType {
    my $self = shift;

    my $c = $self->config;
    return 'ISO' unless $c;
    my $n = $c->findvalue('xlsAAUniversalIDType');
    return 'ISO' unless defined $n && length $n;

    return $n;
}

sub xlsDefaultAuthorPerson {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDefaultAuthorPerson');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsDefaultAuthorRole {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDefaultAuthorRole');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsDefaultAuthorInstitution {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDefaultAuthorInstitution');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsDefaultAuthorSpecialty {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDefaultAuthorSpecialty');
    return '' unless defined $n && length $n;

    return $n;
}

sub xlsDescription {
    my $self = shift;

    my $c = $self->config;
    return '' unless $c;
    my $n = $c->findvalue('xlsDescription');
    return '' unless defined $n && length $n;

    return $n;
}

sub uid {
    my $self = shift;

    return $self->{xlsSourceUID};
}

1;
__END__

=head1 NAME
SOMI::Model::XDSLocalSource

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
