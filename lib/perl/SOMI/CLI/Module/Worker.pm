package SOMI::CLI::Module::Worker;

use strict;
use warnings;

use SOMI::Const;

my $lex = [
    'worker' => [
        'print' => {
            -handler => \&print_workers,
            'id'     => { -type => 'string' },
            'type'   => { -type => 'string' }
        },
        'add' => {
            -handler   => \&add_worker,
            'id'       => { -type => 'string', required => 1 },
            'type'     => [ 'alert', 'worker', 'metric', 'reporter' ],
            'name'     => { -type => 'string' },
            'enabled'  => { -type => 'boolean', default  => 'yes' },
            'schedule' => { -type => 'integer', -format => 'duration', default  => 'off' },
            'class'    => { -type => 'string', required => 1 },
            'config'   => { -type => 'object', -format => 'variable' }
        },
        'set' => {
            -handler   => \&change_worker,
            'id'       => { -type => 'string', required => 1 },
            'type'     => [ 'alert', 'worker', 'metric', 'reporter' ],
            'name'     => { -type => 'string' },
            'enabled'  => { -type => 'boolean' },
            'schedule' => { -type => 'integer', -format => 'duration' },
            'class'    => { -type => 'string' },
            'config'   => { -type => 'object', -format => 'variable' }
        },
        'remove' => {
            -handler => \&remove_worker,
            'id'     => { -type => 'string', 'required' => 1 }
        }
    ]
];

sub getlex {
    return $lex;
}

sub add_worker {
    my $cli    = shift;
    my $params = shift || {};

    return (1, "");
}

sub change_worker {
    my $cli    = shift;
    my $params = shift || {};

    return (1, "");
}

sub remove_worker {
    my $cli    = shift;
    my $params = shift || {};

    return (1, "");
}

sub print_workers {
    my $cli    = shift;
    my $params = shift || {};

    return (1, "");
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Worker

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
