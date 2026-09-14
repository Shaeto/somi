package SOMI::Widgets::DICOM::Studies;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Scopes;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки таблицы исследований
sub draw_list {
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::STUDYLIST) ) {

        # может управлять списком
        $r = $self->template('list.mt')->process($page, $self);
    }
    elsif ( $page->user->roles->canRead(SOMI::Scopes::STUDYLIST) ) {

        # может только читать
        $r = $self->template('list.mt')->process($page, $self);
    }
    else {
        # нет прав на данные
        $r = $self->noaccess($page);
    }

    return $r;
}

sub draw_study_details {
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::STUDYLIST) ) {
        $r = $self->template('details.mt')->process($page, $self);
    }
    else {
        $r = $self->noaccess($page);
    }

    return $r;
}

sub draw_study_tracking {
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::STUDYLIST) ) {
        $r = $self->template('tracking.mt')->process($page, $self);
    }
    else {
        $r = $self->noaccess($page);
    }

    return $r;
}

1;
__END__

=head1 NAME
SOMI::Widgets::DICOM::Studies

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
