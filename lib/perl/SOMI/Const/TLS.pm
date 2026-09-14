package SOMI::Const::TLS;

use strict;
use warnings;

use constant PROFILES => qw/ NONE BASIC AES BCP-195 BCP-195-ND BCP-195-EXT /;

# return tls profile command line options corresponding to the selected somi tls profile name
sub get_dcmtk_tls_profile_cmdline {
    my $profile = shift;

    return undef unless $profile;

    return '--profile-bcp195'    if $profile eq 'BCP-195';
    return '--profile-bcp195-nd' if $profile eq 'BCP-195-ND';
    return '--profile-bcp195-ex' if $profile eq 'BCP-195-EXT';
    return '--profile-basic'     if $profile eq 'BASIC';
    return '--profile-aes'       if $profile eq 'AES';
    return '--profile-null'      if $profile eq 'NONE';

    return undef;
}

1;
__END__

=head1 NAME
SOMI::Const::TLS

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
