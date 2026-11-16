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

            my $auth = SOMI::Auth->new;
            $auth->log( $page->log );
            my $remote_address = $page->stash('remote_address') // '';
            my ( $user, $message ) = $auth->authen_cred( $remote_address, $username, $password );
            if ( !defined($user) ) {
                $login_message = '{=!' . $message . '!=}';
                last;
            }

            # вроде все хорошо, сообщаем клиенту идентификатор сессии и токен доступа
            $page->res->code(302);
            $page->res->cookies(
                Mojo::Cookie::Response->new(
                    name     => 'SomiToken',
                    value    => $user->access_token,
                    path     => '/',
                    httponly => 0,
                    secure   => 1,
                    samesite => 'Lax',
                )
            );

            $page->res->headers->location( $login_target // '/' );

            # сохраняем адрес с которого авторизовался пользователь
            $page->session->remote_address($remote_address);

            # сохраняем пользователя в сессии
            $user->store( $page->session );

            return $self->template('authorized.mt')->process( $page, $self, $login_target );
        }
    }

    my $serial  = SOMI::Model::Router->serial;
    my $version = SOMI::Model::Router->version;

    return $self->template('form.mt')->process( $page, $self, $serial, $version, $login_message // '', $login_target );
}

1;
