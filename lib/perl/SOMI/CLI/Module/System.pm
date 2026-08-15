package SOMI::CLI::Module::System;

use strict;
use warnings;

use POSIX qw(strftime);
use SOMI::Const;
use SOMI::Model::Router;
use SOMI::Utils::Units;

my $lex = [
    'system' => [
        'serial' => [
            'print' => {
                -handler => \&print_serial
            }
        ],
        'hwid' => [
            'print' => {
                -handler => \&print_hwid
            }
        ],
        'uptime' => [
            'print' => {
                -handler => \&print_uptime
            }
        ],
        'registration' => [
            'print' => {
                -handler => \&print_registration,
                section  => [ 'name', 'email', 'addr', 'phone' ]
            }
        ]
    ]
];

sub getlex {
    return $lex;
}

sub print_serial {
    my $cli    = shift;
    my $params = shift || {};

    return (1, SOMI::Model::Router::serial);
}

sub print_hwid {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    # load current list of local dicom devices
    my ($value, $cond) = $config->get_scalar('hardwareId');

    if (!defined($value)) {
        $cli->error("Failed to get system HWID: $cond");
        return (0, undef);
    }
    return (1, "$value");
}

sub print_uptime {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    # load current list of local dicom devices
    my ($value, $cond) = $config->get_scalar('sysUpTime');

    if (!defined($value)) {
        $cli->error("Failed to get system uptime: $cond");
        return (0, undef);
    }
    return (1, "$value");
}

sub print_registration {
    my $cli    = shift;
    my $params = shift || {};

    my $r = '';

    if ( exists( $params->{section} ) ) {
        my %reginfo = SOMI::Model::Router::registration;

        $r = $reginfo{ $params->{section} } if exists( $reginfo{ $params->{section} } );
    }
    else {
        $r = SOMI::Model::Router::registration;
    }

    return (1, "$r");
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::System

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
