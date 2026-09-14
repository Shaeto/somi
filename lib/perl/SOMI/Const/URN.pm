package SOMI::Const::URN;

use strict;
use warnings;

# the documents URN prefixes (don't forget a trailing ":" symbol)
# follow RFC 8141

# general document
use constant DOCUMENT => 'urn:somi:document:';

# workflow documents
use constant WORKFLOW_ALGORITHM => 'urn:somi:workflow:exec:alg:';
use constant WORKFLOW_BLOCK     => 'urn:somi:workflow:exec:block:';
use constant TEMPLATE           => 'urn:somi:template:';

# data tables (formely known as user defined tables = UDT)
use constant DATA_TABLE => 'urn:somi:datatable:';

# code of the lua script
use constant LUA_CODE => 'urn:somi:script:lua:';

# DICOM PART10 document
use constant DICOM_PART10 => 'urn:somi:dicom:part10:';

# HL7 message document
use constant HL7MESSAGE => 'urn:somi:hl7:message:';

# a general JSON document
use constant JSON => 'urn:somi:json:';

# a single string document
use constant STRING => 'urn:somi:string:';

1;
__END__

=head1 NAME
SOMI::Const::URN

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
