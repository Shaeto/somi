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
