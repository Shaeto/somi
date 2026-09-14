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
