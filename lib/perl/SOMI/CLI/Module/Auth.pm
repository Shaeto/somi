package SOMI::CLI::Module::Auth;

use strict;
use warnings;

my $lex = [
    auth => [
        token => [
            # создаётся автоматически
        ],
        password => [
            policy => [
                print => {
                    -handler => \&print_password_policy
                },
                'set' => {
                    -handler => \&set_password_policy,
                    value    => [ "any", "min8_1l_1n", "min8_1l_1n_1s", "min8_1ul_1ll_1n", "min8_1ul_1ll_1n_1s" ]
                },
            ]
        ]
    ]
];

sub getlex {
    my $mod = shift;
    my $cli = shift;

    $cli->make_menu('oauthAccessTable', $lex->[ 0*2 + 1 ]->[ 0*2 + 1]);

    return $lex;
}

sub print_password_policy {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $value, $cond ) = $config->get_scalar('passwordPolicyPattern');
    if ( !defined($value) ) {
        $cli->error("failed to get password policy: $cond");
        return (0, undef);
    }

    return (1, "$value");
}

sub set_password_policy {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my $value = $params->{value} // '';
    if ( !length($value) ) {
        $cli->error('value parameter is empty');
        return (0, undef);
    }

    my ( $r, $cond ) = $config->set_scalar('passwordPolicyPattern', $value);
    if ( !defined($r) ) {
        $cli->error("failed to set password policy: $cond");
        return (0, undef);
    }
    return (1, '');
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Auth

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
