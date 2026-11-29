#!/usr/bin/env perl
use strict;
use warnings;
use utf8;

use FindBin;

use Mojolicious::Lite -signatures;
use Mojo::JSON;
use Mojo::File;

use SOMI::Lib;
use SOMI::Const;
use SOMI::Model::Session;
use SOMI::UI::App;
use SOMI::UI::BootstrapPage;
use SOMI::Log;
use SOMI::Locale;

# Включаем режим прокси для встроенных серверов (morbo, daemon)
$ENV{MOJO_REVERSE_PROXY} = 1;

# вычисляем стандартные пути до ресурсов приложения
my $assets_root  = Mojo::File->new("$FindBin::Bin/../assets")->realpath;
my $widgets_root = Mojo::File->new("$FindBin::Bin/../widgets")->realpath;
my $public_root  = Mojo::File->new("$FindBin::Bin/../public")->realpath;
my $lib_root     = Mojo::File->new("$FindBin::Bin/../lib")->realpath;

BEGIN { unshift @INC, "$FindBin::Bin/../lib" }

# Конфигурация сервера Hypnotoad
app->config(
    hypnotoad => {
        listen   => [SOMI::Const::WEBUI_BASE_URL],
        workers  => 4,
        pid_file => SOMI::Const::WEBUI_PID_FILE,
        proxy    => 1,
    },
    somi_assets_path => $assets_root
);

# Прогреваем кэш локализации в мастер-процессе ДО форка воркеров
SOMI::Locale::preloadLocales(qw/ru en/);

# Инициализируем лог и приложение один раз при старте воркера
my $log = SOMI::Log->new( path => SOMI::Const::ADMINUI_LOG_FILE );
app->log($log);
my $somi_app = SOMI::UI::App->new( SOMI::Const::WEB_PATH, { log => $log } );

# Читаем секретную фразу используемую для сессий
my $secret = $ENV{SOMI_SESSION_SECRET};

# Если не задано в окружении, читаем из защищенного файла на сервере
if ( !$secret && -r '/etc/somi/session.secret' ) {
    $secret = Mojo::File->new('/etc/somi/session.secret')->slurp;
    chomp $secret;
}

# Приложение не должно запускаться со слабым или дефолтным ключом в продакшене
die "SESSION_SECRET is not configured!" unless $secret && length($secret) >= 32;

app->secrets( [$secret] );

# Параметры сессионной печеньки
#app->sessions->encrypted(1);
app->sessions->cookie_name('SomiSession');

#app->sessions->default_expiration( 3600 * 8 );
app->sessions->default_expiration(0);
app->sessions->samesite('Lax');
app->sessions->secure(1);

# Регистрируем MIME-тип для ES-модулей JavaScript
app->types->type( mjs => 'text/javascript; charset=UTF-8' );

# Добавляем нашу стандартную папку public (/usr/share/somi/web/public)
app->static->paths( [$public_root] );

# Удаляем стандартную иконку mojo
delete app->static->extra->{'favicon.ico'};

helper serve_safe_file => sub ( $c, $root_dir, $rel_path ) {
    my @parts = grep { length $_ } split '/', $rel_path;
    return $c->reply->not_found unless @parts;

    my $target      = $root_dir->child(@parts);
    my $root_prefix = $root_dir->to_string . '/';

    return $c->reply->not_found if index( $target->to_abs->to_string, $root_prefix ) != 0;
    return $c->reply->not_found unless -f $target;

    return $c->reply->file($target);
};

# Дополнительно настраиваем отдачу из /usr/share/somi/web/assets и /usr/share/somi/web/widgets:
get '/assets/*filepath' => sub ($c) {
    return $c->serve_safe_file( $assets_root, $c->param('filepath') );
};

get '/widgets/*widget_path/assets/*filepath' => sub ($c) {
    my $widget_path = $c->param('widget_path');
    my $filepath    = $c->param('filepath');

    return $c->reply->not_found if $widget_path =~ /\.\./;
    return $c->serve_safe_file( $widgets_root, "$widget_path/assets/$filepath" );
};

# Указываем пространство имен для плагинов веб-сервера
unshift @{ app->plugins->namespaces }, 'SOMI::Web::Plugin';

# Каталог, куда дополнительные пакеты кладут свои модули плагинов
my $plugins_dir = Mojo::File->new("$lib_root/SOMI/Web/Plugin");

if ( -d $plugins_dir ) {

    # Находим все .pm файлы и сортируем по имени для предсказуемого порядка загрузки
    for my $file ( $plugins_dir->list->grep(qr/\.pm$/)->sort->each ) {
        my $plugin_name = $file->basename('.pm');
        app->log->info("Loading web plugin: SOMI::Web::Plugin::$plugin_name");

        # Загружаем плагин и передаем ему ссылки на основные объекты SOMI
        app->plugin(
            $plugin_name => {
                somi_app => $somi_app,
                log      => app->log,
            }
        );
    }
}

# отрисовка визуального элемента
any ['GET'] => '/widget.cgi' => { format => 0 } => sub ($c) {

    my $req = $c->req;

    # Определяем параметры ответа
    my ( $code, $res ) = ( 200, $c->res );

    # Загружаем сессию и пользователя
    my $session = SOMI::Model::Session->new($c);
    my $user    = $session->user;

    if ( !defined($user) ) {

        # пользователь неизвестен, ошибка
        return $c->render( text => 'Unauthorized', status => 401 );
    }

    # идентификатор и параметры отображения искомого элемента
    my $wid     = $req->param("w");
    my $wparams = $req->param("wp");

    # инициализируем класс генерации тела визуального элемента
    my $body = SOMI::UI::Element->new( $somi_app, $req, $res, $user, $session, { log => $log } );

    # на каком языке говорить будем ?
    $body->locale( $session->param('locale') // $user->locale // $req->param('locale') // $c->cookie('SomiSigninLocale')
          // 'en_EN' );

    # сохраняем адрес клиента
    $body->stash( 'remote_address', $c->tx->remote_address );

    # ставим предварительный код статуса
    $res->code($code);

    # генерируем html код страницы на основе визуального элемента
    my $output = $body->render( $wid, $wparams );

    # заголовки ответа
    my $msg = $res->message || $res->default_message;
    $res->headers->status( $res->code . ' ' . $msg );
    $res->headers->cache_control('no-store, no-cache, must-revalidate');

    $res->body($output) if defined($output);

    $c->rendered;
};

# вызов библиотечного метода
any '/call.cgi' => { format => 0 } => sub ($c) {

    my $req = $c->req;
    my $res = $c->res;

    # Загружаем сессию и пользователя
    my $session = SOMI::Model::Session->new($c);
    my $user    = $session->user;

    if ( !defined($user) ) {

        # пользователь неизвестен, ошибка
        return $c->render( text => 'Unauthorized', status => 401 );
    }

    # создаем экземпляр класса обслуживающего список визуальных элементов
    my $widgets = SOMI::Widgets->new( { log => $log } );
    if ( !defined($widgets) ) {
        return $c->render(
            text   => 'Failed to load widgets engine',
            status => 500
        );
    }

    # идентификатор и параметры отображения искомого элемента
    my $wid     = $req->param("w");
    my $wparams = $req->param("wp");

    # создаем экземпляр визуального элемента
    my ( $widget, $msg ) = $widgets->make( $wid, $wparams );
    if ( !defined($widget) ) {
        return $c->render(
            text   => "Failed to load widget $wid",
            status => 500
        );
    }

    # вызываем контроллер
    my ( $code, $type, $output ) = $widget->handle_call( $somi_app, $req, $res, $session, $user );

    # Response headers
    $res->code($code);
    $msg = $res->message || $res->default_message;
    $res->headers->status( $res->code . ' ' . $msg );

    if ( $type eq 'json' ) {
        $res->headers->content_type('application/json; charset=UTF-8');
    }
    else {
        $res->headers->content_type('text/html');
    }

    $res->headers->cache_control('no-store, no-cache, must-revalidate');

    # уведомляем поток вывода что будем выводить utf-8 последовательности
    binmode( STDOUT, ":utf8" );

    if ( defined($output) ) {
        if ( $type eq 'json' ) {
            $res->body( Mojo::JSON::encode_json($output) );
        }
        else {
            $res->body($output);
        }
    }

    $c->rendered;
};

# обработчик отрисовки приложения
any '/:page' => { page => '', format => 0 } => [ page => [ 'index.cgi', 'login.cgi', 'logout.cgi' ] ] => sub ($c) {

    my $page_name = $c->stash('page');
    my $req       = $c->req;

    # Определяем параметры ответа
    my ( $code, $res ) = ( 200, $c->res );

    # Задаем стартовый виджет и его параметры
    my $widget = $req->param('app') // 'somi.widgets.app.main';
    my $widget_params;

    # Загружаем сессию и пользователя
    my $session = SOMI::Model::Session->new($c);
    my $user    = $session->user;

    # Инициализируем генератор страницы
    my $page = SOMI::UI::BootstrapPage->new( $somi_app, $req, $res, $user, $session, { log => $log } );

    # Определение локали
    my $locale;
    $locale = $session->param('locale')                     if !defined($locale) && defined($session);
    $locale = $user->locale                                 if !defined($locale) && defined($user);
    $locale = $req->param('locale')                         if !defined($locale);
    $locale = ( $c->cookie('SomiSigninLocale') || 'en_EN' ) if !defined($locale);
    $page->locale($locale);

    # сохраняем адрес клиента
    $page->stash( 'remote_address', $c->tx->remote_address );

    # Проверка маршрута согласно ситуации
    if ( !defined($user) ) {

        # пользователь неизвестен, направляем на авторизацию
        $code          = 401 unless $page_name eq 'login.cgi';
        $widget        = 'somi.widgets.app.signin';
        $widget_params = [];

        # сохраняем путь куда направлялся запрос
        $page->stash( 'login_target' => $req->url->path_query ) unless $page_name eq 'login.cgi' || $page_name eq 'logout.cgi';
    }
    else {
        # пользователь известен
        if ( $page_name eq 'login.cgi' ) {
            $widget        = 'somi.widgets.app.signin';
            $widget_params = [];
        }
        elsif ( $page_name eq 'logout.cgi' ) {
            $widget        = 'somi.widgets.page.signout';
            $widget_params = [];
        }
        elsif ( $user->roles->has(SOMI::Scopes::APP_CHANGE_PASSWORD) ) {

            # пользователь обязан поменять пароль для продолжения
            $widget        = 'somi.widgets.app.change_password';
            $widget_params = [];
        }
    }

    # ставим предварительный код статуса
    $res->code($code);

    $page->favicon( '/assets/images/favicon.svg', 'image/svg+xml' );

    # генерируем html код страницы на основе визуального элемента
    my $html = $page->render( $widget, $widget_params );

    # заголовки ответа
    my $msg = $res->message || $res->default_message;
    $res->headers->status( $res->code . ' ' . $msg );
    $res->headers->cache_control('no-store, no-cache, must-revalidate');

    if ( $page_name eq 'logout.cgi' ) {

        # удаляем сессию
        $session->delete;
    }

    if ( !defined($html) ) {
        return $c->render(
            text   => sprintf( "Failed to generate page based on %s !!!", $widget ),
            status => 500
        );
    }

    return $c->render( text => $html );
};

# перед запуском сервера выставляем umask чтобы разрешить членам группы доступ до сокета
my $old_umask;
app->hook(
    before_server_start => sub ( $server, $app ) {
        $old_umask = umask(0007);
    }
);

# Возвращаем исходный umask сразу после того, как сервер начал слушать сокет
Mojo::IOLoop->next_tick(
    sub {
        umask($old_umask) if defined $old_umask;
    }
);

app->start;

__END__

=head1 NAME
SOMI UI Application Server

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
