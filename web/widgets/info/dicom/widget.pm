package SOMI::Widgets::Info::DICOM;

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
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::STAT) ) {
        my $info = {
            storageNumber              => $page->config->get_scalar('storageNumber', 0, 0),
            storagesObjects             => $page->config->get_scalar('storagesObjects', 0, 0),
            storagesSize               => $page->config->get_scalar('storagesSize', 0, 0),
            aeLocalNumber              => $page->config->get_scalar('aeLocalNumber', 0, 0),
            aeStudiesReceived          => $page->config->get_scalar('aeStudiesReceived', 0, 0),
            aeObjectsReceived           => $page->config->get_scalar('aeObjectsReceived', 0, 0),
            aeObjectsDuplicatesReceived => $page->config->get_scalar('aeObjectsDuplicatesReceived', 0, 0),
            aeBytesReceived            => $page->config->get_scalar('aeBytesReceived', 0, 0),
            aeReceiveTime              => $page->config->get_scalar('aeReceiveTime', 0, 0),
            aeBytesSent                => $page->config->get_scalar('aeBytesSent', 0, 0),
            aeTransmitTime             => $page->config->get_scalar('aeTransmitTime', 0, 0),
            routeNumber                => $page->config->get_scalar('routeNumber', 0, 0),
            routeStudiesRouted         => $page->config->get_scalar('routeStudiesRouted', 0, 0),
            routeObjectsRouted          => $page->config->get_scalar('routeObjectsRouted', 0, 0),
            routeBytesRouted           => $page->config->get_scalar('routeBytesRouted', 0, 0),
            routeTransferTime          => $page->config->get_scalar('routeTransferTime', 0, 0),
            routeErrors                => $page->config->get_scalar('routeErrors', 0, 0),
            routeLastErrorTime         => $page->config->get_scalar('routeLastErrorTime', 0, 0)
        };

        # может смотреть статистику
        $r = $self->template('view.mt')->process($page, $self, $info);
    }
    else {
        # нет прав на данные
        $r = $self->template('noaccess.mt')->process();

        # TODO: вообще такого не должно происходить и тут нужно бы позаботиться о аудите
    }

    return $r;
}

1;
__END__

=head1 NAME
SOMI::Widgets::Info::DICOM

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
