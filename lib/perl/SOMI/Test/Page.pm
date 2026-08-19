package SOMI::Test::Page;

use strict;
use warnings;

use SOMI::UI::App;
use SOMI::Model::Router;
use SOMI::Model::Session;
use SOMI::Message::Request;
use SOMI::Message::Response;
use SOMI::UI::Page;

use Mojo::Log;
use Data::UUID;

sub create_test_page {
    my $class = shift // 'SOMI::UI::Page';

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

    my $user = SOMI::Model::User->new({ sub => 'test', name => 'tester' }, [ 'somi.read' ], $somi->credentials);
    return undef unless defined $user;

    $session->user($user);

    my $app_path = $ENV{'SOMI_APP_PATH'};

    # вычисляем корневой каталог тестового проекта
    if ( !defined($app_path) && exists( $INC{'SOMI/Test/Page.pm'} ) ) {
        my $path = $INC{'SOMI/Test/Page.pm'};

        $path =~ s/^(.+)[\\\/]lib[\\\/]perl[\\\/]SOMI.*$/$1/g;
        $app_path = "$path/web";
    }

    my $widgets_path;
    if (defined($app_path)) {
        $widgets_path = "$app_path/widgets";
    }

    my $page = "$class"->new( SOMI::UI::App->new($app_path), $request, $response, $user, $session, { log => $log, widgets_path => $widgets_path } );

    return $page;
}

1;
__END__

=head1 NAME
SOMI::Test::Page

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
