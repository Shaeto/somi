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
