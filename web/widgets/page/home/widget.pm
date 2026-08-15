package SOMI::Widgets::Page::Home;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Roles;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки элемента
sub draw {
    my $self    = shift;
    my $page    = shift;

    my $active_widget_id = $page->req->param('w') // 'somi.widgets.info.status';
    my $active_widget_params = $page->req->param('wp') // '';

    return $self->template('template.mt')->process($page, $self, $active_widget_id, $active_widget_params);
}

1;
__END__

=head1 NAME
SOMI::Widgets::Page::Home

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
