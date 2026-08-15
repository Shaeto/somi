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
            sysUpTime    => $page->config->get_scalar('sysUpTime', 0, 0),
            somiUpTime => $page->config->get_scalar('somiUpTime', 0, 0),
            platform     => $page->config->get_scalar('platform', 0, ''),
            serialNumber => $page->config->get_scalar('serialNumber', 0, ''),
            hardwareId   => $page->config->get_scalar('hardwareId', 0, ''),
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

1;
__END__

=head1 NAME
SOMI::Widgets::Info::Product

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
