package SOMI::Conf::DB;

use strict;
use warnings;

use DBI;
use SOMI::SysConst;

# returns pair (DBI connection object, error message string)
sub connect {
    my $connect = DBI->connect(
        'dbi:Pg:dbname=' . SOMI::SysConst::VENDOR_DB_NAME,
        SOMI::SysConst::VENDOR_DB_USER,
        '', { AutoCommit => 1, RaiseError => 0, PrintError => 0 }
    ) || undef;

    return ( $connect, undef ) if defined($connect);

    return ( undef, $DBI::errstr );
}

1;
__END__

=head1 NAME
SOMI::Conf::DB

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
