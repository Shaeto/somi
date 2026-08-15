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
        _widgets_root => $widgets_path,
        _web_root     => $widgets_web_path
    };

    return $self;
}

sub _load_widget {
    my $ws         = shift;
    my $definition = shift;
    my $path       = shift;
    my $web_path   = shift;

    if ( ref($definition) eq 'HASH' ) {

        # проверка минимальная на данный момент
        my $name = $definition->{name};
        if ( defined($name) && !exists( $ws->{$name} ) ) {
            $ws->{$name} = $definition;
            $ws->{$name}->{path} = $path;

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
    my @find_dirs;

    push @find_dirs, $path;

    my $ws = {};

    find sub {
        my $file_name = $File::Find::name;

        if ( $file_name =~ /\/widget\.yaml$/ && -f $file_name ) {
            my $w = YAML::XS::LoadFile $file_name;

            if ( ref($w) eq 'HASH' && exists( $w->{widget} ) ) {
                if ( ref( $w->{widget} ) eq 'HASH' ) {

                    # описание для одного элемента
                    _load_widget( $ws, $w->{widget}, $File::Find::dir, $web_path . substr( $File::Find::dir, length($path) ) );
                }
                elsif ( ref( $w->{widget} ) eq 'ARRAY' ) {

                    # описание нескольких элементов
                    foreach my $wi ( @{ $w->{widget} } ) {
                        _load_widget( $ws, $wi, $File::Find::dir, $web_path . substr( $File::Find::dir, length($path) ) );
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

    return $self->{_widgets_root} unless defined($value);
    $self->{_widgets_root} = $value;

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
    my $pkg_file = $meta->{path} . '/widget.pm';

    if ( -s $pkg_file ) {
        require $pkg_file;

        my $w = "$pkg"->new(
            $self->inherit_params({
                web_path => $meta->{web_path},
                path     => $meta->{path},
                meta     => $meta
            }),
            $wparams
        );
        return ( undef, "class $pkg constructor returned error" ) unless $w;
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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
