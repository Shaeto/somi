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
