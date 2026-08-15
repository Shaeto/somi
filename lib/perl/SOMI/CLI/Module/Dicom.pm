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
