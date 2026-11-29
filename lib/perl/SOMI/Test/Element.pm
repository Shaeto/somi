package SOMI::Test::Element;

use strict;
use warnings;

use SOMI::UI::App;
use SOMI::Model::Router;
use SOMI::Model::Session;
use SOMI::Message::Request;
use SOMI::Message::Response;
use SOMI::UI::Element;
use SOMI::Test::Config;

use Mojo::Log;
use Data::UUID;

sub create_test_element {
    my $class = shift // 'SOMI::UI::Element';

    my $log = Mojo::Log->new;
    return undef unless defined $log;

    my $somi = SOMI::Model::Router->new;
    return undef unless defined $somi;

    my $request = SOMI::Message::Request->new;
    return undef unless defined $request;

    my $response = SOMI::Message::Response->new;
    return undef unless defined $response;

    my $sid = Data::UUID->new->create_str();
    my $session = SOMI::Model::Session->new($sid);
    return undef unless defined $session;

    my $user = SOMI::Model::User->new({ sub => 'test', name => 'tester' }, [ 'somi.write' ], $somi->credentials);
    return undef unless defined $user;

    $session->user($user);

    my $app_path = $ENV{'SOMI_APP_PATH'};

    # вычисляем корневой каталог тестового проекта
    if ( !defined($app_path) && exists( $INC{'SOMI/Test/Element.pm'} ) ) {
        my $path = $INC{'SOMI/Test/Element.pm'};

        $path =~ s/^(.+)[\\\/]lib[\\\/]perl[\\\/]SOMI.*$/$1/g;
        $app_path = "$path/web";
    }

    my $widgets_path = $ENV{'SOMI_WIDGETS_PATHS'};
    if (!defined($widgets_path) && defined($app_path)) {
        $widgets_path = "$app_path/widgets";
    }

    my $elm = "$class"->new( SOMI::UI::App->new($app_path), $request, $response, $user, $session, { log => $log, widgets_path => $widgets_path, test_env => 1 } );
    $elm->config(SOMI::Test::Config->new({ access_token => 'test' }, {}));

    # уведомляем поток вывода что будем выводить utf-8 последовательности
    binmode(STDOUT, ":utf8");

    return $elm;
}

1;
__END__

=head1 NAME
SOMI::Test::Element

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
