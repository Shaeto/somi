package SOMI::Config;

use strict;
use warnings;

# класс доступа к конфигурационным записям продукта
# это посредник позволяющий абстрагироваться от конкретной технологии
# применённой в текущей версии - SNMP, WEB API, и т п

use parent 'SOMI::Base';

use SOMI::Const;
use Mojo::UserAgent;

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class       = shift;
    my $credentials = shift // {};
    my $self        = $class->SUPER::new(@_);
    my $params      = shift // {};

    return undef unless exists( $credentials->{access_token} ) || exists( $credentials->{user_name} );

    @{$self}{ keys %$_ } = values %$_ for {
        _credentials  => $credentials,
        _url        => $params->{url}   // SOMI::Const::WEBAPI_BASE_URL,
        _cache_data => $params->{cache} // 0,
        _cache      => {}
    };

    return $self;
}

sub url {
    my $self = shift;

    return $self->{_url} . '/api/properties';
}

# создает и возвращает агента связи с бд конфигурации СОМИ
sub agent {
    my $self = shift;

    return $self->{_ua} if exists( $self->{_ua} );

    my $ua = Mojo::UserAgent->new;

    if ( exists( $self->{_credentials}->{access_token} ) ) {
        $ua->on(
            start => sub {
                my ( $ua, $tx ) = @_;
                $tx->req->headers->accept("*/*");
                $tx->req->headers->authorization( 'Bearer ' . $self->{_credentials}->{access_token} );
                if ( exists( $self->{_credentials}->{client_addr} ) ) {
                    $tx->req->headers->add( 'X-Forwarded-For' => $self->{_credentials}->{client_addr} );
                }
            }
        );
    }
    else {
        $ua->on(
            start => sub {
                my ( $ua, $tx ) = @_;
                $tx->req->headers->accept("*/*");
                $tx->req->headers->authorization( "Digest username=\""
                      . $self->{_credentials}->{user_name}
                      . "\", client_id=\""
                      . $self->{_credentials}->{client_id}
                      . "\"" );
                $tx->req->headers->add( 'X-Forwarded-For' => $self->{_credentials}->{client_addr} );
                $tx->req->headers->add( 'X-NSSOMI-Scopes' => join( ' ', @{ $self->{_credentials}->{scopes} } ) );
            }
        );
    }

    $self->{_ua} = $ua;

    return $ua;
}

# получение сообщения об ошибке или из тела ответа или из его заголовков
sub _error_message {
    my $res = shift;

    my $j = $res->json;

    if ( exists( $j->{error} ) && exists( $j->{error}->{message} ) ) {
        return $j->{error}->{message};
    }

    return $res->message;
}

# чтение содержимого таблицы конфигурации
# параметр $uri - имя таблицы
# результат - undef если не получилось прочитать
#           - ссылка на hash где ключ есть OID записи а значение - ссылка на hash представляющий саму запись
sub get_table {
    my $self = shift;
    my $uri  = shift;
    my $meta = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    if ( $self->{_cache_data} && exists( $self->{_cache}->{$uri} ) && defined( $self->{_cache}->{$uri} ) ) {

        # возвращаем таблицу с мета-данными
        return $self->condition( $self->{_cache}->{$uri}, 'OK' ) if $meta;

        # возвращаем только массив записей таблицы
        return $self->condition( $self->{_cache}->{$uri}->{value}, 'OK' );
    }

    my $table;

    eval {
        my $r = $self->agent->get( $self->url . "/$uri" );

        my $res = $r->result;

        return $self->condition( undef, _error_message($res) ) if $res->is_error;

        $table = $res->json;
    };
    if ($@) {
        return $self->condition( undef, $@ );
    }

    $self->{_cache}->{$uri} = $table if $self->{_cache_data} && defined($table);

    # возвращаем таблицу с мета-данными
    return $self->condition( $table, 'OK' ) if $meta;

    # возвращаем только массив записей таблицы
    return $self->condition( $table->{value}, 'OK' );
}

# чтение записи таблицы конфигурации
# параметр $uri   - идентификатор таблицы
#          $id    - идентификатор записи в таблице
#          $entry - bool, если true то возвращается результат уровня вхождения
# результат - undef если не получилось прочитать
#           - ссылка на hash представляющий найденную запись
sub get_record {
    my $self  = shift;
    my $uri   = shift;
    my $id    = shift;
    my $entry = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    return $self->condition( undef, 'Invalid argument' ) unless defined($id) && length($id);

    my $record;
    eval {
        my $r = $self->agent->get( $self->url . "/$uri/$id" );

        my $res = $r->result;

        return $self->condition( undef, _error_message($res) ) if $res->is_error;

        $record = $res->json;
    };
    if ($@) {
        return $self->condition( undef, $@ );
    }

    # возвращаем запись с мета-данными
    return $self->condition( $record, 'OK' ) if $entry;

    # возвращаем только данные записи
    return $self->condition( $record->{value}, 'OK' );
}

# добавление новой записи в таблицу конфигурации
# параметр $uri    - идентификатор таблицы
#          $record - hash полей создаваемой записи
# результат - undef если произошла ошибка добавления
#           - новая запись
sub add_record {
    my $self   = shift;
    my $uri    = shift;
    my $record = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    return $self->condition( undef, 'Invalid argument' ) unless defined($record) && ref($record) eq 'HASH';

    my $r = $self->agent->post( $self->url . "/$uri" => json => { value => $record } );

    my $res = $r->result;

    return $self->condition( undef, _error_message($res) ) unless $res->is_success;

    return $self->condition( $res->json, 'OK' );
}

# изменение существующей записи таблицы конфигурации
# параметр $uri    - идентификатор таблицы
#          $id     - идентификатор изменяемой записи
#          $record - hash полей изменяемой записи
# результат - undef если произошла ошибка изменения
#           - измененная запись
sub set_record {
    my $self   = shift;
    my $uri    = shift;
    my $id     = shift;
    my $record = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    return $self->condition( undef, 'Invalid argument' ) unless defined($id) && length($id);

    return $self->condition( undef, 'Invalid argument' ) unless defined($record) && ref($record) eq 'HASH';

    my $r = $self->agent->put( $self->url . "/$uri/$id" => json => { value => $record } );

    my $res = $r->result;

    return $self->condition( undef, _error_message($res) ) unless $res->is_success;

    return $self->condition( $res->json, 'OK' );
}

# удаление существующей записи из таблицы конфигурации
# параметр $uri    - идентификатор таблицы
#          $id     - идентификатор удаляемой записи
# результат - undef если произошла ошибка удаления
#           - идентификатор удаленной записи
sub delete_record {
    my $self = shift;
    my $uri  = shift;
    my $id   = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    return $self->condition( undef, 'Invalid argument' ) unless defined($id) && length($id);

    my $r = $self->agent->delete( $self->url . "/$uri/$id" );

    my $res = $r->result;

    return $self->condition( undef, _error_message($res) ) unless $res->is_success;

    return $self->condition( $id, 'OK' );
}

# удаление всех записей таблицы
# параметр $uri    - идентификатор таблицы
# результат - undef если произошла ошибка удаления
#           - идентификатор таблицы
sub delete_records {
    my $self = shift;
    my $uri  = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && length($uri);

    my $r = $self->agent->delete( $self->url . "/$uri" );

    my $res = $r->result;

    return $self->condition( undef, _error_message($res) ) unless $res->is_success;

    return $self->condition( $uri, 'OK' );
}

# чтение скалярного поля конфигурации
# параметр $uri - имя или OID поля
# параметр $meta - 1 если хотим получить также мета информацию о скаляре,
# параметр $default - значение которое необходимо вернуть если не получилось прочитать скаляр
#  в этом случае значение будет в поле { value }
# результат - пара (undef, сообщение) если не получилось прочитать и не задано $default
#           - $default - если не получилось прочитать и задано $default
#           - пара (значение, OK) если значение считалось
#           - значение если задано $default
sub get_scalar {
    my $self    = shift;
    my $uri     = shift;
    my $meta    = shift;
    my $default = shift;

    return $self->condition( $default, 'Invalid argument', !defined($default) ) unless defined($uri);

    my $res;

    eval {
        my $r = $self->agent->get( $self->url . "/$uri" );

        $res = $r->result;
    };

    return $self->condition( $default, $@, !defined($default) ) if $@;

    return $self->condition( $default, _error_message($res) ) unless $res->is_success;

    return $self->condition( $meta ? $res->json : $res->json->{value}, 'OK', !defined($default) );
}

# установка скалярного поля конфигурации
# параметр $uri - имя или OID поля
#          $value - значение для установки
# результат - undef если не получилось прочитать
#           - установленное значение
sub set_scalar {
    my $self  = shift;
    my $uri   = shift;
    my $value = shift;

    return $self->condition( undef, 'Invalid argument' ) unless defined($uri) && defined($value);

    my $r = $self->agent->put( $self->url . "/$uri" => json => { value => $value } );

    my $res = $r->result;

    return $self->condition( undef, _error_message($res) ) unless $res->is_success;

    return $self->condition( $value, 'OK' );
}

sub DESTROY {
}

1;
__END__

=head1 NAME
SOMI::Config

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
