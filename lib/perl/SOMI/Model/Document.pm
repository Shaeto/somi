package SOMI::Model::Document;

use strict;
use warnings;

use URI::Escape;

use SOMI::Const;
use SOMI::Const::URN;
use SOMI::Content::Type;
use SOMI::Utils::Path;
use SOMI::Utils::File;
use SOMI::Stream;
use SOMI::Untaint;
use SOMI::Utils::DateTime;
use SOMI::Content::Type;

sub new {
    my $class        = shift;
    my $urn          = shift;
    my $url          = shift;
    my $content_type = shift || 'application/octet-stream';
    my $meta         = shift || {};

    my $ct;
    if ( ref($content_type) eq 'SOMI::Content::Type' ) {
        $ct = $content_type;
    }
    else {
        $ct = SOMI::Content::Type->new($content_type);
    }

    my $self = {
        _meta         => $meta,
        _urn          => $urn,
        _url          => $url,
        _content_type => $ct,
        _is_text      => 0
    };

    bless $self, $class;
    return $self;
}

# load document from an url
sub load {
    return new(@_);
}

sub create {
    my $self = shift;
    my $path = shift;    # optional, the destination file path

    if ( !defined($path) ) {
        $path = SOMI::Const::DOCUMENTS_PATH;
    }

    return ( 0, "Document folder $path does not exists" ) unless -d $path;

    my $file_name = $self->file_name;

    my $file_path = SOMI::Untaint::untaint_path( $path . '/' . $file_name, $path );
    return ( 0, "Failed to validate the destination file path for : [$path] [$file_name]" ) unless defined($file_path);

    return ( 0, "Document file path is already exists : $file_path" ) if -f $file_path;

    my ( $stream, $errstr ) = $self->stream;

    return ( undef, $errstr ) unless defined($stream);

    my $status;

    ( $status, $errstr ) = $stream->open;

    return ( $status, $errstr ) unless $status;

    open( my $fh, ">:raw", $file_path ) or return ( undef, "Failed to open file $file_path" );

    while ( !$stream->eof ) {
        my ( $data, $len ) = $stream->read(65536);

        last unless defined($data) && $len;

        # how to check write is successful ?
        print $fh $$data;
    }

    close($fh);

    # set the document meta fields
    $self->created( SOMI::Utils::DateTime::format_datetime_iso8601(time) );
    $self->url("file://$file_path");

    return ( 1, 'OK' );
}

sub update {
    my $self    = shift;
    my $new_doc = shift;

    # todo: bad algorithm, better to create new url and replace it instead of slow rewriting

    my ( $input_stream, $errstr ) = $new_doc->stream;
    return ( undef, $errstr ) unless defined($input_stream);

    my $status;

    ( $status, $errstr ) = $input_stream->open;
    return ( $status, $errstr ) unless $status;

    # read all data from input document
    my $input_data;
    while ( !$input_stream->eof ) {
        my ( $data, $len ) = $input_stream->read(65536);

        last unless defined($data) && $len;

        $input_data .= $$data;
    }
    $input_stream = undef;

    my $output_stream;
    ( $output_stream, $errstr ) = $self->stream;
    return ( undef, $errstr ) unless defined($output_stream);

    ( $status, $errstr ) = $output_stream->open( { mode => 'write' } );
    return ( $status, $errstr ) unless $status;

    ( $status, $errstr ) = $output_stream->write( \$input_data );
    return ( undef, 'Failed to write ' . length($input_data) . ' bytes to ' . $self->url ) unless $status;

    $self->updated( SOMI::Utils::DateTime::format_datetime_iso8601(time) );

    return ( 1, 'OK' );
}

sub delete {
    my $self = shift;

    my ( $stream, $errstr ) = $self->stream;

    return ( 0, $errstr ) unless defined($stream);

    return $stream->unlink;
}

sub base_urn {
    return SOMI::Const::URN::DOCUMENT;
}

# unique (in the router scope) id
sub urn {
    my $self  = shift;
    my $value = shift;

    $self->{_urn} = $value if defined($value);

    return $self->{_urn};
}

# the document local id (last part of URN)
sub id {
    my $self = shift;

    return $self->{_id} if exists( $self->{_id} );

    my $urn = $self->urn;
    my $ide = substr( $self->urn, length( $self->base_urn ) );
    my $id  = URI::Escape::uri_unescape($ide);
    utf8::decode($id);

    $self->{_id} = $id;

    return $self->{_id};
}

# return a document specific file name
sub file_name {
    my $self   = shift;
    my $suffix = shift;

    my ( $name, $ext ) = ( $self->id, '.dat' );

    $name .= $suffix if defined($suffix) && length($suffix);

    return SOMI::Utils::Path::encode_name($name) . $ext;
}

sub validate {
    my $self = shift;

    my $id = $self->id;

    # id validator
    return ( undef, 'Identifier is too long' ) unless length($id) < 256;

    return ( 1, 'OK' );
}

# generate identifier based on the document content or header
sub gen_id {

    # let caller to choose it
    return undef;
}

sub url {
    my $self  = shift;
    my $value = shift;

    $self->{_url} = $value if defined($value);

    return $self->{_url};
}

sub content_type {
    my $self  = shift;
    my $value = shift;

    $self->{_content_type} = SOMI::Content::Type->new($value) if defined($value);

    return $self->{_content_type};
}

# ISO 8601 document creation timestamp
sub created {
    my $self  = shift;
    my $value = shift;

    $self->{_created} = $value if defined($value);

    return $self->{_created};
}

# ISO 8601 document modification timestamp
sub updated {
    my $self  = shift;
    my $value = shift;

    $self->{_updated} = $value if defined($value);

    return $self->{_updated};
}

# open stream to access the document data
sub stream {
    my $self = shift;

    my $stream = SOMI::Stream->new( $self->url );

    return ( undef, 'Failed to open ' . $self->url ) unless defined($stream);

    return ( $stream, 'OK' );
}

# reads and returns the document content
# caller can try to request mime type of the content
sub content {
    my $self   = shift;
    my $params = shift || {};

    return $self->{_is_text} ? $self->_content_utf8 : $self->_content_binary;
}

# return a binary content of the document
sub _content_binary {
    my $self = shift;

    my ( $stream, $errstr ) = $self->stream;

    return ( undef, $errstr ) unless defined($stream);

    my $status;

    ( $status, $errstr ) = $stream->open;

    return ( undef, $errstr ) unless $status;

    my $content;

    while ( !$stream->eof ) {
        my ( $data, $len ) = $stream->read(65536);

        last unless defined($data) && $len;
        $content .= $$data;
    }

    return ( \$content, $self->content_type );
}

# return a textual content of the document
sub _content_utf8 {
    my $self = shift;

    my ( $stream, $errstr ) = $self->stream;

    return ( undef, $errstr ) unless defined($stream);

    my $status;

    ( $status, $errstr ) = $stream->open( { 'utf8' => 1 } );

    return ( undef, $errstr ) unless $status;

    my $content;

    while ( !$stream->eof ) {
        my $line = $stream->readline;

        last unless defined($line);
        $content .= $line;
    }

    return ( \$content, $self->content_type );
}

# get the document meta information
sub meta {
    my $self   = shift;
    my $fields = shift;

    if ( defined($fields) && ref($fields) eq 'HASH' ) {

        # may be not safe for deep copy
        $self->{_meta} = { %{ $self->{_meta} }, %{$fields} };
    }

    return $self->{_meta};
}

sub get_class {
    my $uid = shift;

    if ( $uid eq '1.2.840.10008.5.1.4.1.1.104.1' ) {
        return 'SOMI::Model::Document::PDF';
    }

    return 'SOMI::Model::Object';
}

sub load_class {
    my $name = get_class(@_);

    #  require $name;

    return $name;
}

1;
__END__

=head1 NAME
SOMI::Model::Document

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
