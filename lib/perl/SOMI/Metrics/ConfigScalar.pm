package SOMI::Metrics::ConfigScalar;

use strict;
use warnings;

use parent 'SOMI::Metrics::Metric';

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

sub run {
    my $self = shift;
    my $man  = shift;

    my $config = $man->config;

    if ( !defined($config) ) {
        $self->log->error('Failed to connect to config interface of the router');
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    my $key   = $self->config->{scalar}->{value};
    my $value = $config->get_scalar($key);

    if ( !defined $value ) {
        $self->log->error("Failed to read $key");
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    $self->metric($value);

    return;
}

1;
__END__

=head1 NAME
SOMI::Metrics::ConfigScalar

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
