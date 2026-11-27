package SOMI::Widgets;

# класс для работы с библиотекой элементов пользовательского интерфейса

use strict;
use warnings;

use parent 'SOMI::Base';

use SOMI::Const;

use Mojo::Parameters;

use File::Find;

use YAML::XS;

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);

    my $params = shift // {};

    my $widgets_path     = $params->{widgets_path}     // SOMI::Const::WIDGETS_PATH;
    my $widgets_web_path = $params->{widgets_web_path} // '/widgets';

    my $widgets = load_widgets( $widgets_path, $widgets_web_path );

    if ( !defined $widgets ) {
        $self->log->error("Failed to load widgets from $widgets_path!");
        return undef;
    }

    @{$self}{keys %$_} = values %$_ for {
        _widgets      => $widgets,
        _widgets_root => [ split(/:/, $widgets_path) ],
        _web_root     => $widgets_web_path
    };

    return $self;
}

sub _load_widget {
    my $ws         = shift;
    my $definition = shift;
    my $paths      = shift;
    my $web_path   = shift;

    if ( ref($definition) eq 'HASH' ) {

        # проверка минимальная на данный момент
        my $name = $definition->{name};
        if ( defined($name) && !exists( $ws->{$name} ) ) {
            $ws->{$name} = $definition;
            $ws->{$name}->{paths} = $paths;

            # вычисляем путь до компонента для обращения через web, если он не задан явно в конфигурации
            if ( !exists( $ws->{$name}->{web_path} ) ) {
                $ws->{$name}->{web_path} = $web_path;
            }
        }
    }
}

sub load_widgets {
    my $path     = shift;
    my $web_path = shift;


    # разрешаем задать несколько базовых путей для ресурсов виджетов
    my @paths = split(/:/, $path);
    # но использовать для поиска widget.yaml мы будем только первый
    my $def_find_path = $paths[0];
    my @find_dirs;
    push @find_dirs, $def_find_path;

    my $ws = {};

    find sub {
        my $file_name = $File::Find::name;

        if ( $file_name =~ /\/widget\.yaml$/ && -f $file_name ) {
            my $w = YAML::XS::LoadFile $file_name;

            if ( ref($w) eq 'HASH' && exists( $w->{widget} ) ) {
                # относительный путь от корня поиска до описания виджета
                my $widget_relative_path = substr( $File::Find::dir, length($def_find_path) );

                # создаём полный набор всех возможных путёй до ресурсов
                my @widget_paths = map { $_ . $widget_relative_path } @paths;

                if ( ref( $w->{widget} ) eq 'HASH' ) {

                    # описание для одного элемента
                    _load_widget( $ws, $w->{widget}, \@widget_paths, $web_path . $widget_relative_path );
                }
                elsif ( ref( $w->{widget} ) eq 'ARRAY' ) {

                    # описание нескольких элементов
                    foreach my $wi ( @{ $w->{widget} } ) {
                        _load_widget( $ws, $wi, \@widget_paths, $web_path . $widget_relative_path );
                    }
                }
            }
        }
    }, (@find_dirs);

    return $ws;
}

# корневой каталог расположения библиотеки элементов
sub root {
    my $self  = shift;
    my $value = shift;

    # возвращаем первый элемент как приоритетный
    return $self->{_widgets_root}->[0] unless defined($value);

    if (ref($value) eq 'ARRAY') {
        $self->{_widgets_root} = $value;
    } else {
        $self->{_widgets_root} = split(/:/, $value);
    }

    return $self;
}

sub exists {
    my $self = shift;
    my $name   = shift;

    return 1 if exists( $self->{_widgets}->{$name} );

    return 0;
}

sub title {
    my $self = shift;
    my $name   = shift;

    return '' unless defined $name && exists( $self->{_widgets}->{$name} );

    return $self->{_widgets}->{$name}->{title};
}

# создает экземпляр визуального элемента
sub make {
    my $self    = shift;
    my $name    = shift;
    my $wparams = shift;

    return ( undef, "widget $name is unknown" ) unless exists( $self->{_widgets}->{$name} );

    my $meta = $self->{_widgets}->{$name};

    my $pkg      = $meta->{package};
    my $pkg_file = $meta->{paths}->[0] . '/widget.pm';

    if ( -s $pkg_file ) {
        require $pkg_file;

        my $w = "$pkg"->new(
            $self->inherit_params({
                web_path => $meta->{web_path},
                paths    => $meta->{paths},
                meta     => $meta
            }),
            $wparams
        );
        return ( undef, "class $pkg constructor returned error" ) unless $w;
        $w->test_env(1) if $self->test_env;
        return ( $w,    "OK" );
    }

    return ( undef, "Unable to load package $pkg_file" );
}

# метод формирования параметров для указания в
# теге визуального элемента
sub make_wparams {
  my $self  = shift;
  my $pairs = shift;

  return Mojo::Parameters->new->pairs($pairs)->to_string;
}

1;
__END__

=head1 NAME
SOMI::Widgets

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
