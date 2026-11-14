package SOMI::Widgets::Metrics;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Scopes;
use SOMI::Model::Router;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки элемента отображения общей загруженности ЦПУ системы
sub draw_metrics_cpu_load {
    my $self = shift;
    my $page = shift;

    return '{{somi.widgets.control.scalar.output>' . $page->widgets->make_wparams( [ name => 'cpuLoad' ] ) . '}}';
}

# метод отрисовки элемента отображения общей загруженности ЦПУ системы
sub draw_metrics_cpu_proc_load {
    my $self = shift;
    my $page = shift;

    return '{{somi.widgets.control.scalar.output>' . $page->widgets->make_wparams( [ name => 'cpuProcessLoad' ] ) . '}}';
}

# метод отрисовки элемента отображения использованной процессом памяти
sub draw_metrics_mem_proc_usage {
    my $self = shift;
    my $page = shift;

    return '{{somi.widgets.control.scalar.output>' . $page->widgets->make_wparams( [ name => 'memoryProcessUsage', units => 'bytes' ] ) . '}}';
}

1;
__END__

=head1 NAME
SOMI::Widgets::Metrics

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
