package SOMI::Widgets::Info::Product;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Scopes;
use SOMI::Model::Router;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки элемента
sub draw {
    my $self = shift;
    my $page = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::STAT) ) {
        my $info = {
            sysUpTime    => $page->config->get_scalar( 'sysUpTime',    0, 0 ),
            somiUpTime   => $page->config->get_scalar( 'somiUpTime',   0, 0 ),
            platform     => $page->config->get_scalar( 'platform',     0, '' ),
            serialNumber => $page->config->get_scalar( 'serialNumber', 0, '' ),
            hardwareId   => $page->config->get_scalar( 'hardwareId',   0, '' ),
            version      => SOMI::Model::Router->version
        };

        # может смотреть статистику
        $r = $self->template('view.mt')->process($info);
    }
    else {
        # нет прав на данные
        $r = $self->template('noaccess.mt')->process();

        # TODO: вообще такого не должно происходить и тут нужно бы позаботиться о аудите
    }

    return $r;
}

sub draw_product_info_line {
    my $self = shift;
    my $page = shift;

    my $info = {
        sysUpTime    => $page->config->get_scalar( 'sysUpTime',    0, 0 ),
        somiUpTime   => $page->config->get_scalar( 'somiUpTime',   0, 0 ),
        platform     => $page->config->get_scalar( 'platform',     0, '' ),
        serialNumber => $page->config->get_scalar( 'serialNumber', 0, '' ),
        hardwareId   => $page->config->get_scalar( 'hardwareId',   0, '' ),
        version      => SOMI::Model::Router->version
    };

    return $self->template('product_info.mt')->process( $page, $self, $info );
}

1;
__END__

=head1 NAME
SOMI::Widgets::Info::Product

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
