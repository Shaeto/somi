package SOMI::Widgets::App::ChangePassword;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Model::Router;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки элемента
sub draw {
    my $self = shift;
    my $page = shift;

    my $state = $page->req->param('state') // 'notice';

    $self->log->warn("state = $state");

    if ($state eq 'notice') {
        return $self->template('confirm.mt')->process( $page, $self );
    }

    if ( $page->req->method eq 'POST' ) {
        my $newpassword     = $page->req->param('newpassword');
        my $confirmpassword = $page->req->param('confirmpassword');

        if ( !defined($newpassword) || !defined($confirmpassword) || $confirmpassword ne $newpassword ) {
            return $self->template('form.mt')->process( $page, $self, '{=!Passwords do NOT match!!=}' );
        }

        my ( $res, $msg ) =
          $page->config->set_record( 'userAccountTable', $page->user->id, { password => $newpassword } );

        if ( defined($res) ) {
            return $self->template('result.mt')->process( $page, $self );
        }

        return $self->template('form.mt')->process( $page, $self, $msg );
    }

    return $self->template('form.mt')->process( $page, $self );
}

1;
__END__

=head1 NAME
SOMI::Widgets::App::ChangePassword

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
