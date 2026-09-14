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
