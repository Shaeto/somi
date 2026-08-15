#!/usr/bin/perl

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

# подключаем и настраиваем лог
my $log = SOMI::Log->new( path => SOMI::Const::ADMINUI_LOG_FILE );

# грузим базовый класс приложения
my $app = SOMI::UI::App->new(SOMI::Const::WEB_PATH, { log => $log });

# инициализируемся из среды apache cgi и получаем доступ к параметрам веб запроса
my $req = SOMI::Message::Request->new->cgi;

# инициализируем HTTP ответ
my $res = SOMI::Message::Response->new( skip_start_line => 1 );

# пытаемся открыть рабочую сессию запроса
my ($sid, $session);

if (!defined($sid = $req->cookie('SomiSession')) || !defined($session = SOMI::Model::Session->load($sid))) {
  # сессии нет но это не страшно в данном случае
}

# инициализируем класс генерации страницы на основе визуального элемента
my $page = SOMI::UI::BootstrapPage->new( $app, $req, $res, undef, $session, { log => $log } );

# на каком языке говорить будем ?
$page->locale( $req->param('locale') // $page->req->cookie('SomiSigninLocale') // 'en_EN');

# кладём в коробку обмена данными текущее сообщение пользователю и путь куда он изначально хотел
my $login_target = $app->base_url;
$page->stash( 'login_target' => $login_target );

# задаем стартовый элемент
my $app_widget    = 'somi.widgets.app.signin';
my $widget_params = [];

# ставим предварительный код статуса
$res->code(200);

# генерируем html код страницы на основе визуального элемента
my $html = $page->render( $app_widget, $widget_params );

# заголовки ответа
my $msg = $res->message || $res->default_message;
$res->headers->status($res->code . ' ' . $msg);
$res->headers->content_type('text/html; charset=UTF-8');
$res->headers->cache_control('no-store, no-cache, must-revalidate');

# уведомляем поток вывода что будем выводить utf-8 последовательности
binmode( STDOUT, ":utf8" );

$res->body($html);
print $res->to_string;
