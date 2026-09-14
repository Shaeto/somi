package SOMI::CLI::Module::Storage;

use strict;
use warnings;

use POSIX qw(strftime);
use SOMI::Const;
use SOMI::Model::Router;
use SOMI::Utils::Units;

my $lex = [
    'storage' => [
        'info' => {
            -handler => \&info_all_storages
        },
        'study' => [
            'register' => {
                -handler => \&register_study,
                study    => { -type => 'string' },
                storage  => { -type => 'string', -format => 'storage-name' }
            }
        ]
    ]
];

sub getlex {
    my $mod = shift;
    my $cli = shift;

    $cli->make_menu('storageTable', $lex->[0 + 1]);

    return $lex;
}

sub info_all_storages {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    return (1, "not yet implementd");
}

sub register_study {
    my $cli    = shift;
    my $params = shift || {};

    my $study;

    my $storage_name = $params->{storage} || '';
    my $study_uid    = $params->{study}   || '';

    my $storage = SOMI::Model::Storages::load_storage($storage_name);
    if ( !defined($storage) || !$storage->exists ) {
        $cli->error("failed to open storage '$storage_name'");
        return (0, undef);
    }

    require Mojo::UserAgent;

    my $ua = Mojo::UserAgent->new;
    my $tx =
      $ua->post( SOMI::Const::WEBAPI_BASE_URL
          . '/api/storages/'
          . $storage_name
          . '/rs/studies/'
          . $study_uid
          . '/register' => json => {} );

    if ( !$tx->result->is_success ) {
        $cli->error("failed to register study $storage_name:$study_uid");
        return (0, undef);
    }
    return (1, "study $storage_name:$study_uid is registered");
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Storage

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
