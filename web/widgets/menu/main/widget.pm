package SOMI::Widgets::Menu::Main;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use URI::Escape;
use SOMI::Roles;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# доступ до структуры описания меню
sub menu {
    my $self = shift;

    my $a = [];

    if ( exists( $self->{_meta}->{menu} ) && ref( $self->{_meta}->{menu} ) eq 'ARRAY' ) {
        $a = $self->{_meta}->{menu};
    }

    return $a;
}

# создает структуру меню на основании описания и информации о ролях пользователя
# удаляет мертвые узлы, которые не имеют ссылок и подменю
sub _make_menu {
    my $self     = shift;
    my $page     = shift;
    my $menu     = shift;
    my $menu_def = shift;

    my $loc = $page->locale_messages;

    foreach my $def_item ( @{$menu_def} ) {
        if ( ref($def_item) ne 'HASH' ) {
            if ( $def_item eq 'divider' ) {

                # позволяем ставить разделитель только после элемента меню
                if ( scalar( @{$menu} ) && exists( $menu->[-1]->{name} ) ) {
                    push @{$menu}, { divider => 1 };
                }
            }
            next;
        }
        if ( exists( $def_item->{roles} ) ) {
            my $menu_enabled = 0;

            # в описании указаны минимальные роли, проверяем
            my $menu_roles = $def_item->{roles};
            foreach my $r ( @{$menu_roles} ) {
                if ( $page->user->roles->grants($r) ) {

                    # если хотя бы одна из ролей разрешена включаем меню
                    $menu_enabled = 1;
                    last;
                }
            }
            next unless $menu_enabled;
        }
        my $menu_item = { name => $loc->gettext($def_item->{name}) };
        if ( exists( $def_item->{href} ) ) {
            $menu_item->{href} = $def_item->{href};
        }
        elsif ( exists( $def_item->{widget} ) ) {
            my $widget = $def_item->{widget};
            if ( ref($widget) eq 'HASH' ) {
                $menu_item->{href} = '?w=' . $widget->{id};
                my $widget_params = $widget->{params};
                if ( ref($widget_params) eq 'ARRAY' ) {
                    $menu_item->{href} .= '&wp=' . URI::Escape::uri_escape( $page->widgets->make_wparams($widget_params) );
                }
            }
            else {
                $menu_item->{href} = '?w=' . $widget;
            }
        }

        push @{$menu}, $menu_item;

        if ( exists( $def_item->{menu} ) ) {

            # уходим в подменю
            $menu_item->{menu} = [];
            $self->_make_menu( $page, $menu_item->{menu}, $def_item->{menu} );
        }

        if ( exists( $def_item->{handler} ) ) {

            # вызываем подпрограмму дополнительных действий с пунктом меню
            my $handler = $def_item->{handler};
            if ( length($handler) && $self->can($handler) ) {
                $self->$handler( $page, $menu_item );
            }
        }
    }

    # чистим мертвые узлы которые получились из за отсутствия прав у пользователя
    for ( my $i = 0 ; $i < scalar( @{$menu} ) ; ) {
        my $menu_item = $menu->[$i];
        if ( $menu_item->{divider} ) {
            $i++;
            next;
        }
        if ( !exists( $menu_item->{href} ) && ( !exists( $menu_item->{menu} ) || scalar( @{ $menu_item->{menu} } ) == 0 ) ) {
            splice @{$menu}, $i, 1;
        }
        else {
            $i++;
        }
    }
}

# метод отрисовки элемента
sub draw {
    my $self = shift;
    my $page = shift;

    my $menu     = [];
    my $menu_def = $self->menu;

    # основной код наполнения главного меню на основании конфигурации и прав пользователя
    $self->_make_menu( $page, $menu, $menu_def );

    # этот элемент рисуется на окончательном этапе когда страница уже почти готова
    # поэтому мы можем использовать список использованных элементов и модифицировать меню
    # код ниже - добавление дополнительных элементов в меню по требованию от уже загруженных элементов
    foreach my $w ( @{ $page->canvas->actors } ) {
        my $menu_path = $w->additional_menu_path;

        if ( defined($menu_path) && scalar( @{$menu_path} ) ) {

            # теперь нужно проверить достаточно ли у пользователя прав видеть в меню данный элемент

            my $menu_enabled = 0;
            my $menu_roles   = $w->additional_menu_roles;
            if ( defined($menu_roles) && scalar( @{$menu_roles} ) ) {
                foreach my $r ( @{$menu_roles} ) {
                    if ( $page->user->roles->grants($r) ) {

                        # если хотя бы одна из ролей разрешена включаем меню
                        $menu_enabled = 1;
                        last;
                    }
                }
            }
            else {
                $menu_enabled = 1;
            }

            if ($menu_enabled) {
                my $m   = $menu;
                my $mps = scalar( @{$menu_path} );
                for ( my $i = 0 ; $i < $mps ; $i++ ) {
                    my $p = $menu_path->[$i];

                    my $found = 0;
                    foreach my $menu_item ( @{$m} ) {
                        if ( $menu_item->{name} eq $p ) {
                            $m     = $menu_item;
                            $found = 1;
                            last;
                        }
                    }
                    if ( !$found ) {
                        push @{$m}, { name => $p, menu => [] };
                        $m = $m->[-1];
                    }
                    if ( $i == ( $mps - 1 ) ) {
                        $m->{href} = $w->id;
                    }
                    $m = $m->{menu};
                }
            }
        }
    }

    return $self->template('template.mt')->process( $page, $self, $menu );
}

# удалить позже, эксперимент, bootstrap не поддерживает подменю
sub menu_studies_by_storage {
    my $self = shift;
    my $page = shift;
    my $menu = shift;

    my $loc = $page->locale_messages;

    my ( $data, $msg ) = $page->config->get_table('storageTable');
    $data = [] unless defined($data);

    my @submenus;

    foreach my $entry ( @{$data} ) {
        my ( $id, $s ) = ( $entry->{id}, $entry->{value} );
        my $name = $loc->gettext('in storage') . ' <b>' . $s->{'name'} . '</b>';
        push @submenus, { name => $name, widget => { id => 'somi.widgets.config.storageTable.list', params => [ storage => $s->{'name'} ] } };
    }

    if ( scalar(@submenus) ) {
        $menu->{menu} = [] unless exists( $menu->{menu} );
        $self->_make_menu( $page, $menu->{menu}, \@submenus );
    }
}

1;
__END__

=head1 NAME
SOMI::Widgets::Menu::Main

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
