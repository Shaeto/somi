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
