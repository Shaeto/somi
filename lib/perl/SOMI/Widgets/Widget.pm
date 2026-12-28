package SOMI::Widgets::Widget;

# базовый класс для всех визуальных элементов
# предоставляет доступ до самых необходимых данных и методов

use strict;
use warnings;

use parent 'SOMI::Base';

use Mojo::Template;
use Mojo::Parameters;
use Mojo::File qw();
use Mojo::Util qw(xml_escape decode encode);

use Carp qw(croak);

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);

    my $params  = shift // {};
    my $wparams = shift;

    @{$self}{ keys %$_ } = values %$_ for {
        _meta     => $params->{meta},
        _paths    => $params->{paths},
        _web_path => $params->{web_path},
        _cached_mt => { },
        _wparams  => Mojo::Parameters->new
    };

    if ( defined($wparams) ) {
        if ( ref($wparams) eq 'ARRAY' ) {
            $self->{_wparams}->append(@$wparams);
        }
        elsif ( ref($wparams) eq 'HASH' ) {
            while ( my ( $key, $value ) = each(%$wparams) ) {
                $self->{_wparams}->append( $key, $value );
            }
        }
        else {
            $self->{_wparams}->parse($wparams);
        }
    }

    return $self;
}

# абсолютный системный путь до каталога элемента
sub find_path {
    my $self = shift;
    my $name = shift;

    # если имя ресурса не задано возвращаем первый приоритетный путь
    return $self->{_paths}->[0] unless defined($name);
    # подбираем путь в котором есть файл ресурса
    foreach my $p (@{$self->{_paths}}) {
        return $p if -f "$p/$name";
    }
    return $self->{_path}->[0];
}

# параметры визуального элемента
# обычно, параметры указываются в шаблоне {{NAME>PARAMS}}
sub wparams {
    my $self = shift;

    return $self->{_wparams};
}

# HTTP путь до корневого каталога элемента
sub web_path {
    my $self = shift;

    return $self->{_web_path} // '';
}

# HTTP путь до каталога содержащего локальные ресурсы элемента
sub local_assets_web_path {
    my $self = shift;

    return $self->web_path . '/assets';
}

# HTTP путь до каталога содержащего глобальные ресурсы проекта
sub global_assets_web_path {
    my $self = shift;

    return '/assets';
}

# вычисляет HTTP путь до запрошенного ресурса
# если путь начинается с / то подставляется префикс пути до глобального /assets а иначе до assets элемента
sub asset_uri {
    my $self = shift;
    my $path = shift;    # например /images/x.svg

    return '' unless defined($path);

    return $self->global_assets_web_path . '/' . $path if substr( $path, 0, 1 ) eq '/';

    return $self->local_assets_web_path . '/' . $path;
}

# вычисляет путь до ESM модуля
# если путь начинается с / то подставляется префикс пути до глобальной библиотеки приложения
# иначе до локальной библиотеки элемента
# внимание, используется концепция importmap !
sub import_uri {
    my $self = shift;
    my $path = shift;    # например js/scopes.mjs

    return '' unless defined($path);

    return $self->global_assets_web_path . '/' . $path if substr( $path, 0, 1 ) eq '/';

    return $self->local_assets_web_path . '/' . $path;
}

# библиотечный идентификатор элемента
sub name {
    my $self = shift;

    return $self->{_meta}->{name} if exists( $self->{_meta} ) && exists( $self->{_meta}->{name} );
}

# уникальный идентификатор внутри документа
sub id {
    my $self  = shift;
    my $defid = shift;

    my $id;

    # пытаемся выяснить задан ли идентификатор через тег шаблона
    $id = $self->{_wparams}->param('id') if ref( $self->{_wparams} );

    return $id if defined($id) && length($id);

    if ( defined($defid) ) {
        $self->{_custom_id} = $defid;
        return $self;
    }

    return $self->{_custom_id} if exists( $self->{_custom_id} );

    # ничего нет ... пусть об этом позаботится вызывающий

    return undef;
}

# значение для атрибута name, по умолчанию равно значению идентификатора
# может быть передано через параметр >name= виджета
sub dom_name {
    my $self = shift;

    return $self->wparams->param('name') // $self->id;
}

# проверяет в параметрах наличие признака readonly
sub readonly {
    my $self = shift;

    return $self->wparams->param('readonly') // 0;
}

# чтения/запись титульного заголовка элемента
sub title {
    my $self  = shift;
    my $value = shift;

    if ( !defined($value) ) {
        return $self->{_title}         if exists( $self->{_title} );
        return $self->{_meta}->{title} if exists( $self->{_meta}->{title} );
        return '';
    }

    $self->{_title} = $value;

    return $self;
}

# проверка флага "post-rendering" в описании элемента
sub want_post_rendering {
    my $self = shift;

    return 1
      if exists( $self->{_meta}->{view} )
      && exists( $self->{_meta}->{view}->{'post-rendering'} )
      && $self->{_meta}->{view}->{'post-rendering'};

    return 0;
}

# массив задающий путь до данного элемента в меню приложения
# это опциональный способ управления структурой меню
sub additional_menu_path {
    my $self = shift;

    my $a = undef;

    if (   exists( $self->{_meta}->{menu} )
        && ref( $self->{_meta}->{menu} ) eq 'HASH'
        && exists( $self->{_meta}->{menu}->{path} )
        && ref( $self->{_meta}->{menu}->{path} ) eq 'ARRAY' )
    {
        $a = $self->{_meta}->{menu}->{path};
    }

    return $a;
}

# массив задающий список ролей для проверки возможности добавления пункта в меню
# это опциональный способ управления структурой меню
sub additional_menu_roles {
    my $self = shift;

    my $a = undef;

    if (   exists( $self->{_meta}->{menu} )
        && ref( $self->{_meta}->{menu} ) eq 'HASH'
        && exists( $self->{_meta}->{menu}->{roles} )
        && ref( $self->{_meta}->{menu}->{roles} ) eq 'ARRAY' )
    {
        $a = $self->{_meta}->{menu}->{roles};
    }

    return $a;
}

# формирование списка идентификаторов требуемых для элемента ресурсов
# на основе массива ветки описания : widget->view->assets
# разрешено использовать "известные" имена (jquery, bootstrap, datatables, ...)
# для включения необходимого пакета файлов присущих указанным библиотекам
# также можно задавать полные uri от web корня проекта ( - '/assets/somi/mylib.js')
# либо uri до локального ресурса элемента, например - '@assets/js/mylib.js'
# тип ресурса распознается по расширению файла
sub assets {
    my $self = shift;

    return $self->{_cached_assets} if exists( $self->{_cached_assets} );

    my $assets = [];

    if ( exists( $self->{_meta} ) && exists( $self->{_meta}->{view} ) && exists( $self->{_meta}->{view}->{assets} ) ) {

        # получаем список необходимых ресурсов из описания
        my $def_assets = $self->{_meta}->{view}->{assets};

        # теперь необходимо исправить пути до локальных ресурсов если они есть
        foreach my $a ( @{$def_assets} ) {
            my ( $path, $weight, $module );

            if ( ref($a) eq 'HASH' ) {
                if ( exists( $a->{weight} ) ) {
                    $weight = $a->{weight};
                }
                if ( exists( $a->{module} ) ) {
                    $module = $a->{module};
                }
                $path = $a->{name};
            }
            else {
                $path = $a;
            }

            if ( length($path) ) {
                if ( substr( $path, 0, 1 ) eq '@' ) {
                    $path = $self->web_path . '/' . substr( $path, 1 );
                }
                my $info = { path => $path };
                $info->{weight} = $weight if defined($weight);
                $info->{module} = $module if defined($module);
                push @{$assets}, $info;
            }
        }
    }

    $self->{_cached_assets} = $assets;

    return $assets;
}

# формирование списка SVG картинок
# на основе массива ветки описания : widget->view->svg
# разрешены следующий формы задание:
# svg:
# 1.
#   - <имя>
#     файл грузится из /assets/images/<имя>.svg, SVG элементу присваивается идентификатор = имя
# 2.
#   - <?@/путь/имя>
#     файл грузится из локального или глобального пути/<имя>.svg, SVG элементу присваивается идентификатор = имя

sub svgs {
    my $self = shift;

    return $self->{_cached_svgs} if exists( $self->{_cached_svgs} );

    my $svgs = [];

    if ( exists( $self->{_meta} ) && exists( $self->{_meta}->{view} ) && exists( $self->{_meta}->{view}->{svg} ) ) {

        # получаем список SVG
        my $def_svgs = $self->{_meta}->{view}->{svg};

        # теперь необходимо сформировать информацию о каждом
        foreach my $s ( @{$def_svgs} ) {
            my ( $name, $path );

            if ( ref($s) eq 'HASH' ) {
                $name = $s->{name};
                $path = $s->{path};
            }
            else {
                $path = $s;
            }

            if ( substr( $path, 0, 1 ) eq '@' ) {
                $path = $self->web_path . '/' . substr( $path, 1 );
            }
            else {
                if ( index( $path, '/' ) < 0 ) {
                    $path = $self->global_assets_web_path . '/images/' . $path;
                }
            }

            if ( ( !defined($name) || !length($name) ) && $path =~ /([a-zA-Z0-9_\-]+)$/g ) {
                $name = $1;
            }

            push @$svgs, { path => $path . '.svg', name => $name } if defined($name) && defined($path);
        }
    }

    $self->{_cached_svgs} = $svgs;

    return $svgs;
}

# загрузка Mojo::Template шаблона, TODO: это хорошее место для кэширования
# $name есть полное имя ресурса (файла)
sub template {
    my $self = shift;
    my $name = shift;

    my $path = $self->find_path($name) . "/$name";

    return $self->{ _cached_mt }->{ $path } if exists( $self->{ _cached_mt }->{ $path } );

    my $mt = Mojo::Template->new;
    $mt->name($name);

    if ( !-f $path ) {
        croak "Failed to load $path" if $self->test_env;
        return $mt->parse( "<p>{=!Failed to load!=} $path (" . $self->name . ")</p>" );
    }

    my $template = Mojo::File::path($path)->slurp;
    my $encoding = $mt->encoding;
    if ( $encoding && !defined( $template = decode $encoding, $template ) ) {
        croak qq{Template "$path" has invalid encoding} if $self->test_env;
    }

    if ( !defined($template) ) {
        croak "Failed to load $path" if $self->test_env;
        return $mt->parse("<p>{=!Failed to load!=} $path</p>");
    }

    my $compiled = $mt->parse($template);
    return undef unless defined($compiled);
    $self->{ _cached_mt }->{ $path } = $compiled;
    return $compiled;
}

# этот метод вызывается построителем страницы для отображения элемента
# обычно он перенаправляет вызов на ::draw но если в поле описания
# widget->view->handler указан другой обработчик то будет вызван он
sub handle_draw {
    my $self = shift;

    my $handler = 'draw';

    $handler = $self->{_meta}->{view}->{handler} if exists( $self->{_meta}->{view} ) && exists( $self->{_meta}->{view}->{handler} );

    if ( $self->can($handler) ) {
        my $output = $self->$handler(@_);
        return $output unless ref($output) eq 'Mojo::Exception';
        croak $output;
    }
}

# метод контроллера
sub handle_call {
    my $self = shift;

    my $handler = 'call';

    $handler = $self->{_meta}->{call}->{handler} if exists( $self->{_meta}->{call} ) && exists( $self->{_meta}->{call}->{handler} );

    if ( $self->can($handler) ) {
        return $self->$handler(@_);
    }
}

# формирует строку содержащую HTML атрибуты элемента
# - идентификатор и если есть то data-*
sub html_attrs {
    my $self = shift;

    my $attr = 'id="' . xml_escape( $self->id ) . '"';

    my $pairs = $self->wparams->pairs;

    for ( my $i = 0 ; $i < scalar(@$pairs) ; $i += 2 ) {
        if ( index( $pairs->[$i], 'data-' ) == 0 ) {
            $attr .= ' ' . $pairs->[$i] . '="' . xml_escape( $pairs->[ $i + 1 ] ) . '"';
        }
    }

    my $name = $self->wparams->param('name');
    if ( defined($name) ) {
        $attr .= ' name="' . xml_escape($name) . '"';
    }

    my $label_id = $self->wparams->param('label_id');
    if ( defined($label_id) ) {
        $attr .= ' aria-labeledby="' . $label_id . '"';
    }

    return $attr;
}

# метод отрисовки элемента
# $page    - ссылка на страницу
sub draw {
    my $self = shift;
    my $page = shift;

    return '';
}

# метод контроллера
sub call {
    my $self = shift;

    return ( 403, text => 'not implemented' );
}

# отрисовка элемента сообщающего что доступа к данному разделу нет
# это аварийный метод до которого доходить не должно
sub noaccess {
    my $self = shift;
    my $page = shift;

    return '<div>{=!You do not have permission!=}</div>';
}

# destructor
sub DESTROY {

    # destructor
    my $self = shift;
}

1;
__END__

=head1 NAME
SOMI::Widgets::Widget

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
