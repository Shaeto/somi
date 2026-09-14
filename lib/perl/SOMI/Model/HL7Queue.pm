package SOMI::Model::HL7Queue;

use strict;
use warnings;

use SOMI::Model::Router;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # dummy properties
    my $self = { _config => undef };

    bless $self, $class;
    return $self;
}

sub timeToExpire {
    my $self  = shift;
    my $value = shift;

    my $config = SOMI::Model::Router->new->config;

    return undef unless defined($config);

    if ( defined($value) ) {
        return $config->set_scalar( 'hl7RouteTimeToExpire', $value );
    }

    return $config->get_scalar('hl7RouteTimeToExpire');
}

1;
__END__

=head1 NAME
SOMI::Model::HL7Queue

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
