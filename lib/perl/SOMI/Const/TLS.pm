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
