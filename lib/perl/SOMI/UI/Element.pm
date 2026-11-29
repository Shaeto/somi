package SOMI::UI::Element;

use strict;
use warnings;

use parent 'SOMI::Base';

use SOMI::Locale;

use SOMI::Config;
use SOMI::Widgets;
use SOMI::UI::Canvas;

use Mojo::Log;
use Mojo::Util;

sub new {
    my $class   = shift;
    my $app     = shift;
    my $req     = shift;
    my $res     = shift;
    my $user    = shift;
    my $session = shift;

    my $self = $class->SUPER::new(@_);

    my $params = shift // {};

    my $widgets_params = {};

    $widgets_params->{log}      = $params->{log}      if defined( $params->{log} );
    $widgets_params->{logpath}  = $params->{logpath}  if defined( $params->{logpath} );
    $widgets_params->{loglevel} = $params->{loglevel} if defined( $params->{loglevel} );

    $widgets_params->{widgets_path} = $params->{widgets_path} if exists $params->{widgets_path};

    my $widgets = SOMI::Widgets->new($widgets_params);
    return undef unless defined($widgets);
    $widgets->test_env(1) if $self->test_env;

    my $canvas_params = { widgets => $widgets };
    $canvas_params->{log}      = $params->{log}      if defined( $params->{log} );
    $canvas_params->{logpath}  = $params->{logpath}  if defined( $params->{logpath} );
    $canvas_params->{loglevel} = $params->{loglevel} if defined( $params->{loglevel} );

    my $canvas = SOMI::UI::Canvas->new($canvas_params);

    my $page_type = $params->{type} // 'desktop';

    @{$self}{ keys %$_ } = values %$_ for {
        _app     => $app,
        _req     => $req,
        _res     => $res,
        _user    => $user,
        _session => $session,
        _widgets => $widgets,
        _canvas  => $canvas,
        _type    => $page_type,
        _dom     => { head => {} },
        _cached  => {}
    };

    return $self;
}

# базовый URL для всех локальных ресурсов приложения
sub base_url {
    my $self = shift;
    my $path = shift;

    return $self->app->base_url unless defined($path);

    return $self->app->base_url . substr( $path, 1 ) if ( substr( $path, 0, 1 ) eq '/' );

    return $self->app->base_url . $path;
}

# возвращает объект для доступа к данным и параметрам текущего HTTP запроса
sub req {
    my $self = shift;

    return $self->{_req};
}

# возвращает объект HTTP ответа
sub res {
    my $self = shift;

    return $self->{_res};
}

# возвращает объект приложения
sub app {
    my $self = shift;

    return $self->{_app};
}

# чтения/запись ссылки на профиль пользователя
sub user {
    my $self  = shift;
    my $value = shift;

    return $self->{_user} unless defined $value;

    $self->{_user} = $value;
    return $self;
}

# чтения/запись ссылки на сессию
sub session {
    my $self  = shift;
    my $value = shift;

    return $self->{_session} unless defined $value;

    $self->{_session} = $value;
    return $self;
}

# библиотека элементов
sub widgets {
    return shift->{_widgets};
}

# полотно отрисовки html элементов
sub canvas {
    return shift->{_canvas};
}

# страница для отображения на мобильном устройстве ?
sub is_mobile {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_is_mobile} = $value;
        return $self;
    }

    return $self->{_is_mobile} if exists( $self->{_is_mobile} );

    if ( defined( $self->session ) ) {
        my $flag = $self->session->param('is_mobile');
        return $flag if defined($flag);
    }

    my $ua = $self->req->user_agent;

    return undef unless defined($ua);

    require SOMI::Utils::BrowserDetect;

    my $browser = SOMI::Utils::BrowserDetect->new($ua);

    return $browser->mobile;
}

# страница для отображения на экране компьютера ?
sub is_desktop {
    return !shift->is_mobile;
}

# чтения/запись ссылки на базу данных конфигурации
sub config {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_config} = $value;
        return $self;
    }

    return $self->{_config} if exists( $self->{_config} ) && defined( $self->{_config} );

    my $params = $self->inherit_params;

    # запрашиваем кэширование конфигурационных данных, это сильно ускорит построение страницы
    $params->{cache} = 1;

    # получение конфигурации при генерации страницы предусмотрен только по токену доступа
    $self->{_config} = SOMI::Config->new( $self->user->credentials, $params );

    return $self->{_config};
}

# утащено из Mojo::Util
sub _stash {
    my ( $name, $object ) = ( shift, shift );

    # Hash
    return $object->{$name} //= {} unless @_;

    # Get
    return $object->{$name}{ $_[0] } unless @_ > 1 || ref $_[0];

    # Set
    my $values = ref $_[0] ? $_[0] : {@_};
    @{ $object->{$name} }{ keys %$values } = values %$values;

    return $object;
}

# хранилище всякого разного что мы хотим хранить в контексте страницы
# для обмена информацией между элементами в процессе их обработки
sub stash { SOMI::UI::Element::_stash( stash => @_ ) }

# возвращает код активной локализации
# по умолчанию - en_EN
sub locale {
    my $self  = shift;
    my $value = shift;

    if ( !defined($value) ) {
        return $self->{_locale} if exists( $self->{_locale} ) && length( $self->{_locale} );

        return 'en_EN';
    }

    $self->{_locale} = $value;

    # удаляем экземпляр SOMI::Locale если был
    delete $self->{_locale_messages};

    return $self;
}

# идентификатор языка используемый в активной локали ('en', 'ru', ...)
sub lang {
    my $self = shift;

    my $lang;

    # определяем по текущей системной локализации
    my $l = $self->locale;

    my $p = index $l, '_';

    if ( $p > 0 ) {
        $lang = substr $l, 0, $p;
    }
    return $lang || 'en';
}

# возвращает объект наследник от SOMI::Locale
# для доступа к словарю переводов сообщений
sub locale_messages {
    my $self = shift;

    return $self->{_locale_messages} if exists( $self->{_locale_messages} );

    my $locale = SOMI::Locale::initLocale( $self->locale );
    return undef unless defined($locale);
    $self->{_locale_messages} = $locale;
    return $locale;
}

# сохранить или получить текущее активное дерево отрисовки
sub active_tree {
    my $self  = shift;
    my $value = shift;

    return $self->{_active_tree} unless defined($value);

    $self->{_active_tree} = $value;

    return $self;
}

# вычисление титульного заголовка страницы на основе состояния дерева элементов
sub title {
    my $self = shift;

    my $tree = $self->active_tree;

    return '' unless defined($tree) && ref($tree) eq 'HASH' && defined( $tree->{widget} );

    return $tree->{widget}->title;
}

sub render {
    my $self    = shift;
    my $wid     = shift;
    my $wparams = shift;

    # инициализируем поддержку интернационализации, если это еще не было сделано ранее
    my $loc = $self->locale_messages;

    my $tree = $self->canvas->draw( $wid, $self, $wparams );

    return undef unless defined($tree);

    $self->active_tree($tree);

    my $body = $self->canvas->render( $tree, $self );

    # локализация
    # {=!Hello World!!=}

    my $html;

    my $start_pos = 0;
    while ( ( my $pos = index( $body, '{=!', $start_pos ) ) >= 0 ) {
        my $end_pos = index( $body, '!=}', $pos + 3 );
        last unless $end_pos >= 0;

        my $text = substr $body, $pos + 3, ( $end_pos - $pos - 3 );
        my $len  = length($text);

        if ( $pos > $start_pos ) {
            $html .= substr( $body, $start_pos, $pos - $start_pos );
        }
        $start_pos = $end_pos + 3;

        if (substr($text, 0, 1) eq '@') {
            # @ в начале строки означато что требуется экранирование спецсимволов
            $html .= Mojo::Util::xml_escape($loc->gettext(substr($text, 1)));
        } else {
            $html .= $loc->gettext($text);
        }
    }
    if ( $start_pos < length($body) ) {
        if ( $start_pos == 0 ) {
            $html .= $body;
        }
        else {
            $html .= substr( $body, $start_pos );
        }
    }

    return $html;
}

1;
__END__

=head1 NAME
SOMI::UI::Element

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
