package SOMI::Auth;

use strict;
use warnings;

use SOMI::Model::Router;
use SOMI::Model::Session;

use parent 'SOMI::Base';

#### Class Methods ####

sub new { shift->SUPER::new( { event => 'somi.audit.user.login' } ) }

# аутентификация веб клиента по учетным данным
# возвращает пару ($session, $message)
sub authen_cred ($$\@) {
    my $self  = shift;
    my $remote_addr = shift;
    my @creds = @_;

    # имя клиента для веб-админки
    my $client_id = 'somi-admin';

    # создаем интерфейс связи с конфигурацией используя системный аккаунт и данные о адресе источника запроса
    my $somi = SOMI::Model::Router->new( { client_id => $client_id, client_addr => $remote_addr }, $self->inherit_params );

    # пытаемся авторизовать пользователя используя имя и пароль
    my ( $tokens, $msg ) = $somi->access_token( $client_id, $creds[0], $creds[1] );

    if ( !defined($tokens) ) {
        return (undef, $msg);
    }

    my ( $access_token, $expires_in ) = ( $tokens->{access_token}, $tokens->{expires_in} );

    if ( !defined($access_token) ) {
        return (undef, 'internal error - no access_token in response');
    }

    my $userinfo;
    {
        # используя свежеполученный токен доступа пытаемся прочитать информацию о пользователе
        my $usomi = SOMI::Model::Router->new( { access_token => $access_token, client_addr => $remote_addr }, $self->inherit_params );
        ( $userinfo, $msg ) = $usomi->oauth->get_userinfo;

        $self->log->error( "Failed to get userinfo: $msg" ) unless defined($userinfo);
    }

    my $s = SOMI::Model::Session->new;

    my $sid = $s->id();

    # скидываем в сессию все что знаем
    $s->username( $creds[0] );
    $s->hostname($remote_addr);
    $s->param( tokens   => $tokens );
    $s->param( userinfo => $userinfo ) if defined($userinfo);

    $s->expire($expires_in);
    $s->flush();

    $self->log->warn( "user: '" . $creds[0] . "' host: '" . $remote_addr . "'" );

    return ( $s, "OK" );
}

1;
__END__

=head1 NAME
SOMI::Auth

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
