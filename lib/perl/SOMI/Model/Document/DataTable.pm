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
