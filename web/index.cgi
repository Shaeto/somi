#!/usr/bin/perl

# точка динамической генерации страниц приложения

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use SOMI::Model::Session;
use SOMI::UI::App;
use SOMI::UI::BootstrapPage;
use SOMI::Message::Request;
use SOMI::Message::Response;
use SOMI::Log;

#require SOMI::Locale;
#$SOMI::Locale::capture = 1;

# подключаем и настраиваем лог
my $log = SOMI::Log->new( path => SOMI::Const::ADMINUI_LOG_FILE );

# инициализируемся из среды apache cgi и получаем доступ к параметрам веб запроса
my $req = SOMI::Message::Request->new->cgi;

# инициализируем HTTP ответ
my ($code, $res) = (200, SOMI::Message::Response->new( skip_start_line => 1 ));

# грузим базовый класс приложения
my $app = SOMI::UI::App->new( SOMI::Const::WEB_PATH, { log => $log } );

# задаем стартовый элемент
my $widget = $req->param('app') // 'somi.widgets.app.main';
my $widget_params;

# пытаемся открыть рабочую сессию запроса и получить данные о пользователе
my ($sid, $session, $user);

# делаем попытку загрузить текущую сессию
$session = SOMI::Model::Session->load($sid) if defined($sid = $req->cookie('SomiSession'));

# получаем профиль пользователя из сессии если она загрузилась
if (defined($session) && !defined($user = $session->user)) {
  die "Failed to load user from session" unless defined $user;
}

# так, у нас всё есть - инициализируем класс генерации страницы на основе визуального элемента
my $page = SOMI::UI::BootstrapPage->new($app, $req, $res, $user, $session, { log => $log });

# перенаправляем вызывающего если это необходимо
if ( !defined($user) ) {
  # пользователь неизвестен, возвращаем страницу авторизации и соответствующий код
  $code = 401;
  $widget = 'somi.widgets.app.signin';
  $page->stash( 'login_target' => $ENV{'REQUEST_URI'} );
} elsif ( $user->roles->has(SOMI::Scopes::APP_CHANGE_PASSWORD) ) {
  # если пользователь обязан сменить пароль - меняем основное приложение на задачу смены пароля
  $widget = 'somi.widgets.app.change_password';
}

# на каком языке говорить будем ?
my $locale;
# проверяем параметр (устанавливается при переключении языка через быстрое меню) в активной сессии если она есть
$locale = $session->param('locale') if !defined($locale) && defined($session);
# спрашиваем профиль пользователя если он доступен
$locale = $user->locale if !defined($locale) && defined($user);
# если нет то смотрим параметр запроса
$locale = $req->param('locale') if !defined($locale);
# если всё ещё нет то берем из куки или ставим дефолтный
$locale = ($page->req->cookie('SomiSigninLocale') || 'en_EN') if !defined($locale);
$page->locale($locale);

# ставим предварительный код статуса
$res->code($code);

# генерируем html код страницы на основе визуального элемента
my $html = $page->render($widget, $widget_params);

# заголовки ответа
my $msg = $res->message || $res->default_message;
$res->headers->status($res->code . ' '. $msg);
$res->headers->content_type('text/html; charset=UTF-8');
$res->headers->cache_control('no-store, no-cache, must-revalidate');

# уведомляем поток вывода что будем выводить utf-8 последовательности
binmode(STDOUT, ":utf8");

if (defined($html)) {
    $res->body($html);
    print $res->to_string;
} else {
    print sprintf("Failed to generate page based on %s !!!", $widget);
}
