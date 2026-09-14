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
