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
