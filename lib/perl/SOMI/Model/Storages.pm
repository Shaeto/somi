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

use XML::LibXML;
use SOMI::Const;
use SOMI::Model::Storage;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    my $self = { storages => undef };

    bless $self, $class;

    return undef unless $self->config;

    return $self;
}

# load storages from storageTable.xml
sub config {
    my $self = shift;

    return $self->{storages} if exists $self->{storages} && $self->{storages};

    my $x = XML::LibXML->new;
    return undef unless $x;

    my $d;
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . '/storageTable.xml' ); };
    return undef unless $d;

    $self->{storages} = $d;

    return $d;
}

# write storages config to the xml file
sub write_config {
    my $self     = shift;
    my $filename = shift;

    return 0 unless defined $filename;

    my $x = $self->config;

    return 0 unless $x;

    $x->toFile( $filename, 0 );

    return 1;
}

# get number of storages
sub num {
    my $self = shift;

    my $c = $self->config;

    return $c->findvalue('count(//record)');
}

# load storage from XML node
sub _load_storage_node {
    my $node = shift;

    my $name   = $node->findvalue('name');
    my $config = {
        'dataset-path'        => $node->findvalue('dataset-path'),
        'metadata-path'       => $node->findvalue('metadata-path'),
        'how-long-keep-studies' => $node->findvalue('how-long-keep-studies'),
        'how-long-keep-orders'  => $node->findvalue('how-long-keep-orders'),
        'how-long-keep-hl7'     => $node->findvalue('how-long-keep-hl7'),
        'quota-size'          => $node->findvalue('quota-size'),
        'type'               => $node->findvalue('type'),
        uid                       => $node->findvalue('uid'),
        storageIndex              => $node->findvalue('storageIndex')
    };

    return SOMI::Model::Storage->new( $name, $config );
}

# load storage by name
sub load_storage {
    my $name = shift;

    $name = 'default' unless defined($name);

    my $x = XML::LibXML->new;
    return undef unless $x;

    my $d;
    eval { $d = $x->parse_file( SOMI::Const::CONF_PATH . '/storageTable.xml' ); };
    return undef unless $d;

    my $n = $d->findnodes( '//record[name=\'' . $name . '\']' );
    return undef unless $n;

    return _load_storage_node( $n->get_node(1) );
}

# get storage class SOMI::Model::Storage by index
sub storage {
    my $self  = shift;
    my $index = shift;

    my $c = $self->config;
    my $n;

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{name} ) ) {
            $n = $c->findnodes( '//record[name=\'' . $index->{name} . '\']' );
        }
        elsif ( exists( $index->{index} ) ) {
            $n = $c->findnodes( '//record[index=' . $index->{index} . ']' );
        }
    }
    else {
        $n = $c->findnodes( '//record[' . ( $index + 1 ) . ']' );
    }

    return undef unless $n && $n->size() == 1;

    return _load_storage_node( $n->get_node(1) );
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
