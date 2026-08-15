package SOMI::Widgets::App::SignIn;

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

    my $login_message;

    my $login_target = $page->stash('login_target') // $page->req->param('login_target') // '/';

    if ( $page->req->method eq 'POST' && $page->req->param('signin') ) {
        # поступили данные от формы, начинаем процедуру их проверки и попытку авторизации пользователя
        while (1) {
            my $username = $page->req->param('credential_0');
            my $password = $page->req->param('credential_1');

            if ( !defined($username) || !length($username) ) {
                $login_message = '{=!Empty user name!=}';
                last;
            }

            if ( !defined($password) || !length($password) ) {
                $login_message = '{=!Empty password!=}';
                last;
            }

            require SOMI::Auth;

            my ($session, $message) = SOMI::Auth->new->authen_cred($page->req->remote_address, $username, $password);
            if (!defined($session)) {
                $login_message = '{=!' . $message . '!=}';
                last;
            }

            # вроде все хорошо, сообщаем клиенту идентификатор сессии и токен доступа
            $page->res->code(302);
            $page->res->cookies({ name => 'SomiSession', value => $session->id });
            $page->res->cookies({ name => 'SomiToken', value => $session->user->access_token });
            $page->res->headers->location($login_target // '/');

            return $self->template('authorized.mt')->process($page, $self, $login_target);
        }
    }

    my $serial  = SOMI::Model::Router->serial;
    my $version = SOMI::Model::Router->version;

    return $self->template('form.mt')->process( $page, $self, $serial, $version, $login_message // '', $login_target);
}

1;
