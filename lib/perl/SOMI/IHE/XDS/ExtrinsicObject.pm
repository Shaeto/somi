package SOMI::IHE::XDS::ExtrinsicObject;

use strict;
use warnings;

use Data::UUID;
use SOMI::IHE::XDS::UUID qw(xds_uuid);
use SOMI::IHE::XDS::Utils
  qw(xds_add_Slots xds_add_LocalizedString xds_add_Classification xds_add_ExternalIdentifier xds_add_objectRef);

sub import_meta {
    my $doc = shift;    # SOMI::IHE::XDS::Document or child
    my $obj = shift;    # ref to ExtrinsicObject tree (in XML::Compile library format)

    # check if obj is XDSDocumentEntry
    return 0 unless $obj->{objectType} eq 'urn:uuid:7edca82f-054d-47f2-a032-9b2a5b5186c1';
}

1;
__END__

=head1 NAME
SOMI::IHE::XDS::ExtrinsicObject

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
