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
