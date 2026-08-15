#!/usr/bin/perl

# генерация отдельного визуального элемента без окружающей страницы
# может использоваться для подгрузки элементов например в innerHTML и т.п.

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use SOMI::Model::Session;
use SOMI::UI::App;
use SOMI::UI::Element;
use SOMI::Message::Request;
use SOMI::Message::Response;
use SOMI::Log;

# подключаем и настраиваем лог
my $log = SOMI::Log->new( path => SOMI::Const::ADMINUI_LOG_FILE );

# инициализируемся из среды apache cgi и получаем доступ к параметрам веб запроса
my $req = SOMI::Message::Request->new->cgi;

# инициализируем HTTP ответ
my $res = SOMI::Message::Response->new(skip_start_line => 1);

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

die "Failed to load session $sid" unless defined $session;

# получаем профиль пользователя из сессии
my $user = $session->user;

die "Failed to load user from session $sid" unless defined $user;

my $wid = $req->param("w");
my $wparams = $req->param("wp");

# инициализируем класс генерации тела визуального элемента
my $body = SOMI::UI::Element->new($app, $req, $res, $user, $session, { log => $log });

# на каком языке говорить будем ?
$body->locale($session->param('locale') // $user->locale // $req->param('locale') // $req->cookie('SomiSigninLocale') // 'en_EN');

$res->code(200);

# генерируем html код страницы на основе визуального элемента
my $output = $body->render($wid, $wparams);

my $msg = $res->message || $res->default_message;
$res->headers->status($res->code . ' ' . $msg);
$res->headers->content_type('text/html; charset=UTF-8');
$res->headers->cache_control('no-store, no-cache, must-revalidate');

# уведомляем поток вывода что будем выводить utf-8 последовательности
binmode(STDOUT, ":utf8");

if (defined($output)) {
  $res->body($output);
}

print $res->to_string;
