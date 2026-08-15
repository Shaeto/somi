package SOMI::CLI::Module::Document;

use strict;
use warnings;

use Text::Table;
use SOMI::Model::Documents;

my $lex = [
    'document' => [
        'print' => {
            -handler => \&print_documents,
            urn      => { -type => 'string', default => '' }
        },
        'add' => {
            -handler       => \&add_document,
            urn            => { -type => 'string', default => '' },
            url            => { -type => 'string', default => '' },
            'content-type' => { -type => 'string', default => '' }
        },
        'remove' => {
            -handler => \&remove_document,
            urn      => { -type => 'string', default => '' }
        }
    ]
];

sub getlex {
    return $lex;
}

sub add_document {
    my $cli    = shift;
    my $params = shift || {};

    my ( $dbh, $errstr ) = $cli->dbi;

    return $cli->error($errstr) unless defined($dbh);

    my $docs = SOMI::Model::Documents->new( { dbi => $dbh } );

    return $cli->error('Failed to connect to the document registry database') unless defined($docs);

    my $urn = $params->{urn} || '';
    if ( !length($urn) ) {
        $cli->error('urn parameter is empty');
        return (0, undef);
    }

    my $url = $params->{url} || '';
    if ( !length($url) ) {
        $cli->error('url parameter is empty');
        return (0, undef);
    }

    $url = "file://$url" if substr( $url, 0, 1 ) eq '/';

    my $content_type = $params->{'content-type'} || '';

    my $doc;

    ( $doc, $errstr ) = $docs->load( $urn, $url, $content_type );

    return $cli->error("Failed to load document $urn [$url]") unless defined($doc);

    # validate doc ?

    ( $doc, $errstr ) = $docs->register($doc);

    return $cli->error("Failed to register document $urn: $errstr") unless defined($doc);

    return (1, "");
}

sub remove_document {
    my $cli    = shift;
    my $params = shift || {};

    my ( $dbh, $errstr ) = $cli->dbi;

    return $cli->error($errstr) unless defined($dbh);

    my $docs = SOMI::Model::Documents->new( { dbi => $dbh } );

    return $cli->error('Failed to connect to the document registry database') unless defined($docs);

    my $urn = $params->{urn} || '';

    if ( !length($urn) ) {
        $cli->error('urn parameter is empty');
        return (0, undef);
    }

    my $purn;

    ( $purn, $errstr ) = $docs->delete($urn);

    return $cli->error("Failed to remove document $urn: $errstr") unless defined($purn);

    return (1, "");
}

sub print_documents {
    my $cli    = shift;
    my $params = shift || {};

    my ( $dbh, $errstr ) = $cli->dbi;

    return $cli->error($errstr) unless defined($dbh);

    my $docs = SOMI::Model::Documents->new( { dbi => $dbh } );

    return $cli->error('Failed to connect to the document registry database') unless defined($docs);

    my $urn = $params->{urn} || '';

    my $list;
    ( $list, $errstr ) = $docs->list( { urn => $urn } );

    return $cli->error($errstr) unless defined($list);

    my @document_fields = ( 'urn', 'url', 'created', 'updated', 'content_type' );

    my @cols;
    foreach my $f (@document_fields) {
        push @cols, ( \'| ', { title => $f } );
    }
    my $tb = Text::Table->new(@cols);
    my @data;

    foreach my $doc_attrs ( @{$list} ) {
        my $doc = $docs->load( $doc_attrs->{urn}, $doc_attrs->{url} );

        next unless defined($doc);

        my @row = ( $doc->urn, $doc->url, $doc_attrs->{created}, $doc_attrs->{updated} || '', $doc_attrs->{content_type} );

        push @data, \@row;
    }

    $tb->load( sort { $a->[2] cmp $b->[2] } @data );

    return (1, "$tb");
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Document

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
