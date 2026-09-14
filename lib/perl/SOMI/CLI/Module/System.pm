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
