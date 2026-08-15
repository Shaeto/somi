package SOMI::CLI::Check::Info;

# get router general information

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;
use SOMI::Model::Router;

sub priority {
    return 0;
}

sub group {
    return 'information';
}

sub description {
    return 'NS SOMI';
}

sub run {
    my $self = shift;

    require SOMI::Model::Router;

    $self->info( 'Serial number', SOMI::Model::Router::serial );
    $self->info( 'Version',       SOMI::Model::Router::version );
    my @r = SOMI::Model::Router::registration;
    for ( my $i = 0 ; $i < scalar(@r) ; $i += 2 ) {
        $self->info( 'registration.' . $r[$i], $r[ $i + 1 ] );
    }
    my $config = $self->cli->config;
    if ( defined($config) ) {
        $self->info( 'hwid', $config->get_scalar('hardwareId') || 'unknown' );
    }
    $self->info( 'General info', SOMI::Model::Router::general_info );

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::Info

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
