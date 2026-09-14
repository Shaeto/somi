package SOMI::UI::App;

# базовый класс приложения административного UI СОМИ

use strict;
use warnings;

use parent 'SOMI::Base';

use Mojo::URL;

#### Class Methods ####

sub new {
    my $class = shift;
    my $app_root_file_path = shift;

    my $self = $class->SUPER::new(@_);

    $self-> { _base_url } = '/';
    $self-> { _app_root } = $app_root_file_path;

    return $self;
}

# корневой каталог расположения файлов WEB приложения
sub root {
    my $self  = shift;
    my $value = shift;

    return $self->{_app_root} unless defined($value);
    $self->{_app_root} = $value;

    return $self;
}

# базовый URL для всех локальных ресурсов приложения
sub base_url {
    my $self = shift;

    return $self->{ _base_url };
}

sub login_url {
    my $self = shift;

    return $self->base_url . 'login.cgi';
}

sub logout_url {
    my $self = shift;

    return $self->base_url . 'logout.cgi';
}

# формирует URL для запуска мини-приложения по app/widget id
sub app_url {
    my $self   = shift;
    my $app_id = shift;
    my $params = shift;

    my $url = Mojo::URL->new($self->base_url . 'index.cgi');

    $url->query($params) if defined($params);
    $url->query([ app => $app_id ]);

    return $url->to_string;
}

1;
__END__

=head1 NAME
SOMI::UI::App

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
