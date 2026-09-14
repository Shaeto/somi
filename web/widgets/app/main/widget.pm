package SOMI::Widgets::App::Main;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

sub draw_init {
    my $self    = shift;
    my $page    = shift;

    return $self->template('init.mt')->process($page, $self);
}

# метод отрисовки элемента
sub draw {
    my $self    = shift;
    my $page    = shift;

    my $active_widget_id = $page->req->param('w') // 'somi.widgets.info.status';

    return $self->template('main.mt')->process($page, $active_widget_id);
}

1;
__END__

=head1 NAME
SOMI::Widgets::App::Main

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
