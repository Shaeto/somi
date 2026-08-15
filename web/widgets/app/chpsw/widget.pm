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
