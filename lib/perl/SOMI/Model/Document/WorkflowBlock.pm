package SOMI::Model::Document::WorkflowBlock;

use strict;
use warnings;

use parent 'SOMI::Model::Document';
use YAML;

sub new {
    my $self = shift->SUPER::new(@_);

    $self->{_is_text} = 1;

    $self->content_type('application/x-lua');

    return $self;
}

sub base_urn {
    return SOMI::Const::URN::WORKFLOW_BLOCK;
}

sub schema {
    my $self = shift;

    return $self->{_schema} if exists( $self->{_schema} );

    my ( $stream, $errstr ) = $self->stream;

    return ( undef, $errstr ) unless defined($stream);

    my $status;

    ( $status, $errstr ) = $stream->open( { 'utf8' => 1 } );

    return ( undef, $errstr ) unless $status;

    my $yaml_schema;

    while ( !$stream->eof ) {
        my $line = $stream->readline;

        last unless defined($line);

        if ( index( $line, '--[[' ) == 0 ) {
            while ( !$stream->eof ) {
                my $line = $stream->readline;
                if ( index( $line, '--]]' ) == 0 ) {
                    last;
                }
                $yaml_schema .= $line;
            }
            last;
        }
    }

    my $schema = YAML::Load($yaml_schema);

    $self->{_schema} = $schema;

    return $schema;
}

sub meta {
    my $self = shift;

    if ( !$self->{_meta_loaded} ) {
        my $schema = $self->schema;

        if ( defined($schema) ) {
            $self->{_meta} = { %{ $self->{_meta} }, %{$schema} };
        }
        $self->{_meta_loaded} = 1;
    }
    return $self->SUPER::meta(@_);
}

1;
__END__

=head1 NAME
SOMI::Model::Document::WorkflowBlock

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
