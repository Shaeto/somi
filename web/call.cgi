#!/usr/bin/perl

# вызов метода call визуального элемента и выдача результата
# разновидность контроллера, используется для внутреннего микро-апи административного приложения

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use SOMI::Model::Session;
use SOMI::UI::App;
use SOMI::Widgets;
use SOMI::Message::Request;
use SOMI::Message::Response;
use SOMI::Log;

# подключаем и настраиваем лог
my $log = SOMI::Log->new( path => SOMI::Const::ADMINUI_LOG_FILE );

# инициализируемся из среды apache cgi и получаем доступ к параметрам веб запроса
my $req = SOMI::Message::Request->new->cgi;

# инициализируем HTTP ответ
my $res = SOMI::Message::Response->new( skip_start_line => 1 );

# грузим базовый класс приложения
my $app = SOMI::UI::App->new(SOMI::Const::WEB_PATH, { log => $log });

# пытаемся открыть рабочую сессию запроса
my ($sid, $session);

if (!defined($sid = $req->cookie('SomiSession')) || !defined($session = SOMI::Model::Session->load($sid))) {
  # сессии нет или она истекла - выдаем код ошибки
  $res->code(403);
  my $msg = $res->message || $res->default_message;
  $res->headers->status($res->code . ' ' . $msg);
  $res->headers->cache_control('no-store, no-cache, must-revalidate');
  print $res->to_string;
  exit;
}

# получаем профиль пользователя из сессии
my $user = $session->user;
die "Failed to load user from session $sid" unless defined $user;

# создаем экземпляр класса обслуживающего список визуальных элементов
my $widgets = SOMI::Widgets->new( { log => $log } );
die "Failed to load widgets engine" unless defined $widgets;

my $wid     = $req->param("w") // 'somi.unknown';
my $wparams = $req->param("wp");

# создаем экземпляр визуального элемента
my ( $widget, $msg ) = $widgets->make( $wid, $wparams );
die "Failed to load widget \"$wid\"" unless defined $widget;

# вызываем контроллер
my ( $code, $type, $output ) = $widget->handle_call( $app, $req, $res, $session, $user );

# Response headers
$res->code($code);
$msg = $res->message || $res->default_message;
$res->headers->status($res->code . ' ' . $msg);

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
        require JSON;
        $res->body( JSON->new->encode($output) );
    }
    else {
        $res->body($output);
    }
}

print $res->to_string;
