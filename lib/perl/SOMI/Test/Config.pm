package SOMI::Test::Config;

use strict;
use warnings;

# класс доступа к тестовым конфигурационным записям продукта

use parent 'SOMI::Config';

#### Package Methods ####

#### Class Methods ####

sub new {
    return shift->SUPER::new(@_);
}

sub get_scalar {
    my $self    = shift;
    my $uri     = shift;
    my $meta    = shift;
    my $default = shift;

    return $self->condition( $default // '', 'OK', !defined($default) );
}

1;
__END__

=head1 NAME
SOMI::Test::Config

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
