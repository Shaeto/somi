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
