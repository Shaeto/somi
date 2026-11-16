package SOMI::Auth;

use strict;
use warnings;

use SOMI::Model::Router;
use SOMI::Model::User;

use parent 'SOMI::Base';

#### Class Methods ####

sub new { shift->SUPER::new( { event => 'somi.audit.user.login' } ) }

# аутентификация веб клиента по учетным данным
# возвращает пару ($user, $message)
sub authen_cred ($$\@) {
    my $self        = shift;
    my $remote_addr = shift;
    my @creds       = @_;

    # имя клиента для веб-админки
    my $client_id = 'somi-admin';

    # создаем интерфейс связи с конфигурацией используя системный аккаунт и данные о адресе источника запроса
    my $somi = SOMI::Model::Router->new( { client_id => $client_id, client_addr => $remote_addr }, $self->inherit_params );

    # пытаемся авторизовать пользователя используя имя и пароль
    my ( $tokens, $msg ) = $somi->access_token( $client_id, $creds[0], $creds[1] );

    if ( !defined($tokens) ) {
        return ( undef, $msg );
    }

    my ( $access_token, $expires_in ) = ( $tokens->{access_token}, $tokens->{expires_in} );

    if ( !defined($access_token) ) {
        return ( undef, 'internal error - no access_token in response' );
    }

    my $userinfo;
    {
        # используя свежеполученный токен доступа пытаемся прочитать информацию о пользователе
        my $usomi =
          SOMI::Model::Router->new( { access_token => $access_token, client_addr => $remote_addr }, $self->inherit_params );
        ( $userinfo, $msg ) = $usomi->oauth->get_userinfo;

        $self->log->error("Failed to get userinfo: $msg") unless defined($userinfo);
    }

    my $profile = {};
    $profile->{id}           = $userinfo->{sub}          if exists $userinfo->{sub};
    $profile->{name}         = $userinfo->{name}         if exists $userinfo->{name};
    $profile->{family_name}  = $userinfo->{family_name}  if exists $userinfo->{family_name};
    $profile->{given_name}   = $userinfo->{given_name}   if exists $userinfo->{given_name};
    $profile->{email}        = $userinfo->{email}        if exists $userinfo->{email};
    $profile->{phone_number} = $userinfo->{phone_number} if exists $userinfo->{phone_number};
    $profile->{locale}       = $userinfo->{locale}       if exists( $userinfo->{locale} ) && length( $userinfo->{locale} );

    my @roles       = split( / /, $tokens->{scope} // '' );
    my $credentials = {};

    $credentials->{ access_token } = $access_token;
    $credentials->{ client_addr } = $remote_addr;

    my $user = SOMI::Model::User->new( $profile, \@roles, $credentials );

    if ( !defined($user) ) {
        return ( undef, 'internal error - failed to load user' );
    }

    $self->log->warn( "user: '" . ( $user->id // '???' ) . "' host: '" . $remote_addr . "'" );

    return ( $user, "OK" );
}

1;
__END__

=head1 NAME
SOMI::Auth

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
