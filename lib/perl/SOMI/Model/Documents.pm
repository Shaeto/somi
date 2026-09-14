package SOMI::Model::Documents;

use strict;
use warnings;

use URI::Escape;

use SOMI::Const::URN;
use SOMI::Utils::DateTime;
use SOMI::Model::Document;
use JSON;

sub new {
    my $class  = shift;
    my $params = shift || {};

    my $dbi;

    if ( exists( $params->{dbi} ) && defined( $params->{dbi} ) ) {
        $dbi = $params->{dbi};
    }

    my $self = { _dbi => $dbi };

    bless $self, $class;
    return $self;
}

# generate the next available numeric identifier
# it is just a numeric counter! use it for urn generation to get unique names
sub make_id {
    my $self = shift;
    my $rid  = shift;

    if ( defined($rid) && length($rid) ) {
        return $rid;
    }

    my $stmt = 'select nextval(\'document_id_seq\')';

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $aref = $dbi->selectrow_arrayref($stmt);

    if ( !defined($aref) ) {
        return ( undef, $dbi->errstr );
    }
    return $aref->[0];
}

sub make_urn {
    my $self     = shift;
    my $base_urn = shift || '';
    my $docid    = shift;

    return $docid if index( $docid, 'urn:' ) == 0;

    return $base_urn . URI::Escape::uri_escape_utf8( $self->make_id($docid), '^A-Za-z0-9-._~' );
}

# list documents by meta fields (urn, created, updated etc)
# returns a reference to array of hashes containing document meta
sub list {
    my $self   = shift;
    my $params = shift || {};

    my $stmt =
'select to_char(created, \'YYYY-MM-DD"T"HH24:MI:SS.MSOF\') as created, to_char(updated, \'YYYY-MM-DD"T"HH24:MI:SS.MSOF\') as updated, urn, content_type, url, meta from document where urn like ?';

    my $urnpat = '';
    if ( exists( $params->{urn} ) ) {
        $urnpat = $params->{urn};
    }

    $urnpat .= '%';

    my $query_params = $params->{query_params} || {};

    foreach my $par ( keys %{$query_params} ) {
        if ( $par =~ /^meta\.(.*)/ ) {
            $stmt .= ' AND meta ->> \'' . $1 . '\' like \'' . $query_params->{$par} . '\'';
        }
    }

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $aref = $dbi->selectall_arrayref( $stmt, { Slice => {} }, $urnpat );

    if ( !defined($aref) ) {
        return ( undef, $dbi->errstr );
    }

    return ( $aref, undef );
}

# get document by urn
sub get {
    my $self = shift;
    my $urn  = shift;

    my $stmt =
'select to_char(created, \'YYYY-MM-DD"T"HH24:MI:SS.MSOF\') as created, to_char(updated, \'YYYY-MM-DD"T"HH24:MI:SS.MSOF\') as updated, urn, content_type, url from document where urn=?';

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $href = $dbi->selectrow_hashref( $stmt, undef, $urn );
    if ( !defined($href) ) {
        return ( undef, "$urn is not found" );
    }

    my $d = SOMI::Model::Documents::_load( $href->{urn}, $href->{url}, $href->{content_type} );
    return ( undef, "failed to load document $urn" ) unless defined($d);

    $d->created( $href->{created} );
    $d->updated( $href->{updated} );

    return ( $d, undef );
}

# register document in database
sub register {
    my $self = shift;
    my $doc  = shift;

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $stmt = 'insert into document (created, urn, content_type, url, meta) values (?, ?, ?, ?, ?::jsonb)';
    my $sth  = $dbi->prepare($stmt);
    return ( undef, 'failed to prepare statement: ' . $dbi->errstr ) unless defined($sth);

    my $meta_data = encode_json( $doc->meta ) || '';
    if (
        !$sth->execute(
            SOMI::Utils::DateTime::format_datetime_iso8601(time),
            $doc->urn, $doc->content_type, $doc->url, $meta_data
        )
      )
    {
        return ( undef, 'failed to execute statement: ' . $dbi->errstr );
    }

    return ( $doc, 'OK' );
}

# create and register new document
sub create {
    my $self         = shift;
    my $urn          = shift;
    my $tmp_url      = shift;
    my $content_type = shift || '';
    my $meta         = shift || {};

    # first try to load document and validate it
    my $tmp_doc = SOMI::Model::Documents::_load( $urn, $tmp_url, $content_type, $meta );
    return ( undef, 'failed to open the source document ' . $urn . ' ' . $tmp_url ) unless defined($tmp_doc);

    # validate it there
    my ( $status, $errstr ) = $tmp_doc->validate;
    return ( undef, $errstr ) unless $status;

    # register doc
    ( $tmp_doc, $errstr ) = $self->register($tmp_doc);
    return ( undef, $errstr ) unless defined($tmp_doc);

    # ok the document is registered

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    # try to create new document
    ( $status, $errstr ) = $tmp_doc->create;

    if ( !$status ) {

        # rollback the document creation
        my $stmt = 'delete from document where urn = ?';
        my $sth  = $dbi->prepare($stmt);

        $sth->execute($urn);

        return ( undef, $errstr );
    }

    # now update fields using the create document
    my $stmt2 = 'update document set (content_type, url, meta) = (?, ?, ?::jsonb) where urn=?';
    my $sth2  = $dbi->prepare($stmt2);
    return ( undef, 'failed to prepare statement: ' . $dbi->errstr ) unless defined($sth2);

    my $meta_data = encode_json( $tmp_doc->meta ) || '';

    if ( !$sth2->execute( $tmp_doc->content_type, $tmp_doc->url, $meta_data, $tmp_doc->urn ) ) {
        return ( undef, 'failed to execute statement: ' . $dbi->errstr );
    }

    return ( $tmp_doc, undef );
}

# update document url and mime type
sub update {
    my $self         = shift;
    my $urn          = shift;
    my $tmp_url      = shift;
    my $content_type = shift || '';
    my $meta         = shift || {};

    # first try to load document and validate it
    my ( $doc, $errstr ) = $self->get($urn);
    return ( undef, "failed to open the source document $urn, $errstr" ) unless defined($doc);

    my $tmp_doc = SOMI::Model::Documents::_load( $urn, $tmp_url, $content_type, $meta );
    return ( undef, "failed to load an update for document $urn from $tmp_url ($content_type)" ) unless defined($tmp_doc);

    my $status;
    ( $status, $errstr ) = $tmp_doc->validate;
    return ( undef, $errstr ) unless $status;

    # update document
    ( $status, $errstr ) = $doc->update($tmp_doc);
    return ( undef, $errstr ) unless $status;

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $stmt = 'update document set (updated, content_type, url, meta) = (?, ?, ?, ?::jsonb) where urn=?';
    my $sth  = $dbi->prepare($stmt);
    return ( undef, 'failed to prepare statement: ' . $dbi->errstr ) unless defined($sth);

    my $meta_data = encode_json( $doc->meta ) || '';

    if (
        !$sth->execute(
            SOMI::Utils::DateTime::format_datetime_iso8601(time),
            $doc->content_type, $doc->url, $meta_data, $doc->urn
        )
      )
    {
        return ( undef, 'failed to execute statement: ' . $dbi->errstr );
    }

    return ( $doc, undef );
}

# delete the document record
sub delete {
    my $self = shift;
    my $urn  = shift;

    my ( $doc, $errstr ) = $self->get($urn);

    return ( undef, $errstr ) unless defined($doc);

    my $status;

    ( $status, $errstr ) = $doc->delete;
    return ( undef, $errstr ) unless $status;

    my $dbi = $self->_dbi;
    return ( undef, 'failed to connect database' ) unless defined($dbi);

    my $stmt = 'delete from document where urn=?';
    my $sth  = $dbi->prepare($stmt);
    return ( undef, 'failed to prepare statement: ' . $dbi->errstr ) unless defined($sth);

    if ( !$sth->execute($urn) ) {
        return ( undef, 'failed to execute statement: ' . $dbi->errstr );
    }

    return ( $urn, undef );
}

# static method
# load document by urn and url
sub _load {
    my $urn          = shift;
    my $url          = shift;
    my $content_type = shift;
    my $meta         = shift || {};

    my $doc;

    if ( index( $urn, SOMI::Const::URN::WORKFLOW_ALGORITHM ) == 0 ) {
        require SOMI::Model::Document::WorkflowAlgorithm;
        $doc = SOMI::Model::Document::WorkflowAlgorithm->load( $urn, $url, $content_type );
    }
    elsif ( index( $urn, SOMI::Const::URN::TEMPLATE ) == 0 ) {
        require SOMI::Model::Document::Template;
        $doc = SOMI::Model::Document::Template->load( $urn, $url, $content_type, $meta );
    }
    elsif ( index( $urn, SOMI::Const::URN::WORKFLOW_BLOCK ) == 0 ) {
        require SOMI::Model::Document::WorkflowBlock;
        $doc = SOMI::Model::Document::WorkflowBlock->load( $urn, $url, $content_type );
    }
    elsif ( index( $urn, SOMI::Const::URN::DATA_TABLE ) == 0 ) {
        require SOMI::Model::Document::DataTable;
        $doc = SOMI::Model::Document::DataTable->load( $urn, $url, $content_type );
    }
    else {
        $doc = SOMI::Model::Document->load( $urn, $url, $content_type );
    }

    return $doc;
}

# load document by urn and url
sub load {
    my $self = shift;

    return SOMI::Model::Documents::_load(@_);
}

sub _dbi {
    my $self = shift;

    # check the connection status
    if ( exists( $self->{_dbi} ) && defined( $self->{_dbi} ) ) {
        my $dbh = $self->{_dbi};

        # check connection exception
        # https://www.postgresql.org/docs/current/errcodes-appendix.html
        if ( !$dbh->ping() ) {

            # something wrong, so reconnect
            $dbh->disconnect();
            delete( $self->{_dbi} );
        }
    }

    if ( !exists( $self->{_dbi} ) || !defined( $self->{_dbi} ) ) {
        require SOMI::Conf::DB;

        my ( $dbh, $errstr ) = SOMI::Conf::DB::connect();

        $self->{_dbi} = $dbh;
    }

    return $self->{_dbi};
}

1;
__END__

=head1 NAME
SOMI::Model::Documents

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
