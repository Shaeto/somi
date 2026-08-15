package SOMI::Model::Document::Template;

use strict;
use warnings;
use SOMI::Utils::Stash;
use Data::UUID;

use parent 'SOMI::Model::Document';

use SOMI::Const;

sub new {
    my $self = shift->SUPER::new(@_);

    $self->{_is_text} = 1;

    $self->content_type('application/json');

    my $tmpl_url = $self->url() || '';
    $tmpl_url =~ s/^file:\/\///;

    if ( $tmpl_url ne '' && -f "$tmpl_url" ) {
        my %objectHash;
        tie %objectHash, 'SOMI::Utils::Stash', $tmpl_url;
        my $objectStash = \%objectHash;
        if ( exists( $objectStash->{"meta"} ) && ref( $objectStash->{"meta"} ) eq "HASH" ) {
            $self->meta( $objectStash->{"meta"} );
        }
    }

    return $self;
}

sub base_urn {
    return SOMI::Const::URN::TEMPLATE;
}

sub validate {
    my $self = shift;

    return ( undef, 'Template must be presented as a json document' ) unless $self->content_type eq 'application/json';

    my ( $status, $errstr ) = $self->SUPER::validate(@_);
    return ( $status, $errstr ) unless $status;

    return ( 1, 'OK' );
}

sub create {
    my $self = shift;

    return $self->SUPER::create(SOMI::Const::TEMPLATES_PATH);
}

sub newId {
    my $ug = new Data::UUID;
    my $id = $ug->to_string( $ug->create() );

    return $id;
}

1;
__END__

=head1 NAME
SOMI::Model::Document::Template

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
