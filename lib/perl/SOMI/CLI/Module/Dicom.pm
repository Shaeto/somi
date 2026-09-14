package SOMI::CLI::Module::Dicom;

use strict;
use warnings;

use SOMI::Const;

my $lex = [
    'dicom' => [
        'local'  => 'aeLocalTable',
        'remote' => 'aeRemoteTable',
        'acl'    => 'aeACLTable',
        'routes' => 'routeTable',
        'proxies' => 'proxyTable',
        'priors' => 'priorTable'
    ]
];

sub getlex {
    my $mod = shift;
    my $cli = shift;

    for ( my $i = 0 ; $i < scalar( @{ $lex->[ 0 * 2 + 1 ] } ) ; $i+=2 ) {
        my $m = $lex->[ 0 * 2 + 1 ]->[ $i + 1 ];
        if ( ref($m) ne 'ARRAY' ) {
            $lex->[ 0 * 2 + 1 ]->[ $i + 1 ] = [];
            $cli->make_menu( $m, $lex->[ 0 * 2 + 1 ]->[ $i + 1 ] );
        }
    }

    return $lex;
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Dicom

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
