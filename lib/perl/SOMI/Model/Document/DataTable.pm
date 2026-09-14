package SOMI::Model::Document::DataTable;

use strict;
use warnings;

use parent 'SOMI::Model::Document';

use SOMI::Const;
use Text::CSV;
use Try::Tiny;

# internally we store data tables as CSV documents

sub new {
    my $self = shift->SUPER::new(@_);

    $self->{_is_text} = 1;

    $self->content_type('text/csv');

    return $self;
}

sub base_urn {
    return SOMI::Const::URN::DATA_TABLE;
}

sub validate {
    my $self = shift;

    return ( undef, 'DataTable must be presented as a CSV document' ) unless $self->content_type eq 'text/csv';

    my ( $status, $errstr ) = $self->SUPER::validate(@_);
    return ( $status, $errstr ) unless $status;

    # validate CSV ?

    return ( 1, 'OK' );
}

sub create {
    return shift->SUPER::create(SOMI::Const::TABLE_PATH);
}

1;
__END__

=head1 NAME
SOMI::Model::Document::DataTable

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
