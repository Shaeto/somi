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
