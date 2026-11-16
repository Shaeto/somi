#!/usr/bin/env perl
use strict;
use warnings;
use utf8;

use FindBin;

use Mojolicious::Lite -signatures;
use Mojo::File;

use SOMI::Lib;
use SOMI::Const;
use SOMI::Model::Session;
use SOMI::UI::App;
use SOMI::UI::BootstrapPage;
use SOMI::Log;

# Включаем режим прокси для встроенных серверов (morbo, daemon)
$ENV{MOJO_REVERSE_PROXY} = 1;

# Конфигурация сервера Hypnotoad
app->config(
    hypnotoad => {
        listen   => [SOMI::Const::WEBUI_BASE_URL],
        workers  => 4,
        pid_file => SOMI::Const::WEBUI_PID_FILE,
        proxy    => 1,
    }
);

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
app->sessions->cookie_name('SomiSession');
#app->sessions->default_expiration( 3600 * 8 );
app->sessions->default_expiration( 0 );
app->sessions->samesite('Lax');

# Стандартная папка public (/usr/share/somi/web/public)
app->static->paths( ["$FindBin::Bin/../public"] );

# Регистрируем MIME-тип для ES-модулей JavaScript
app->types->type( mjs => 'text/javascript; charset=UTF-8' );

# Дополнительно настраиваем отдачу из /usr/share/somi/web/assets и /usr/share/somi/web/widgets:
my $assets_root  = Mojo::File->new("$FindBin::Bin/../assets")->realpath;
my $widgets_root = Mojo::File->new("$FindBin::Bin/../widgets")->realpath;

helper serve_safe_file => sub ( $c, $root_dir, $rel_path ) {
    my @parts = grep { length $_ } split '/', $rel_path;
    return $c->reply->not_found unless @parts;

    my $target      = $root_dir->child(@parts);
    my $root_prefix = $root_dir->to_string . '/';

    return $c->reply->not_found if index( $target->to_abs->to_string, $root_prefix ) != 0;
    return $c->reply->not_found unless -f $target;

    return $c->reply->file($target);
};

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
my $plugins_dir = Mojo::File->new(SOMI::Const::WEBUI_PLUGIN_PATH);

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

# Обработчик главной страницы (бывший index.cgi)
any [ 'GET', 'POST' ] => '/' => sub ($c) {

    my $req = $c->req;

    # Определяем параметры ответа
    my ( $code, $res ) = ( 200, $c->res );

    # Задаем стартовый виджет
    my $widget = $req->param('app') // 'somi.widgets.app.main';
    my $widget_params;

    # Загружаем сессию и пользователя
    my $session = SOMI::Model::Session->new($c);
    my $user    = $session->user;

    #    if ( defined($session) && !defined($user) ) {
    #        $c->app->log->error("Failed to load user from session") if $c->app->log->can('error');
    #        return $c->render( text => "Failed to load user from session", status => 500 );
    #    }

    # Инициализируем генератор страницы
    my $page = SOMI::UI::BootstrapPage->new( $somi_app, $req, $res, $user, $session, { log => $log } );

    # сохраняем адрес клиента
    $page->stash( 'remote_address', $c->tx->remote_address );

    # Проверка прав и смены пароля
    if ( !defined($user) ) {
        $code   = 401;
        $widget = 'somi.widgets.app.signin';
        $page->stash( 'login_target' => $req->url->path_query );
    }
    elsif ( $user->roles->has(SOMI::Scopes::APP_CHANGE_PASSWORD) ) {
        $widget = 'somi.widgets.app.change_password';
    }

    # Определение локали
    my $locale;
    $locale = $session->param('locale')                             if !defined($locale) && defined($session);
    $locale = $user->locale                                         if !defined($locale) && defined($user);
    $locale = $req->param('locale')                                 if !defined($locale);
    $locale = ( $c->cookie('SomiSigninLocale') || 'en_EN' ) if !defined($locale);
    $page->locale($locale);

    # Генерация HTML

    # ставим предварительный код статуса
    $res->code($code);

    # генерируем html код страницы на основе визуального элемента
    my $html = $page->render( $widget, $widget_params );

    # заголовки ответа
    my $msg = $res->message || $res->default_message;
    $res->headers->status( $res->code . ' ' . $msg );
#    $res->headers->content_type('text/html; charset=UTF-8');
    $res->headers->cache_control('no-store, no-cache, must-revalidate');

    if ( !defined($html) ) {
        return $c->render(
            text   => sprintf( "Failed to generate page based on %s !!!", $widget ),
            status => 500
        );
    }

    # Отправляем готовый HTML (Mojolicious сам закодирует строку в UTF-8 и выставит Content-Length)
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
