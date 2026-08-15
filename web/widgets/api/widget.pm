package SOMI::Widgets::API;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# получение из сессии или установка текущего языка интерфейса
sub call_locale {
    my $self = shift;
    my $app = shift;
    my $req = shift;
    my $res = shift;
    my $session = shift;
    my $user = shift;

    if ( $req->method eq 'PUT' ) {
      my $code = $req->param('code');

      if ($code eq 'en_EN' || $code eq 'ru_RU') {
        $session->param('locale', $code);
        $res->cookies({ name => 'SomiSigninLocale', value => $code });
        return (202, json => { status => { code => 202, status => 'CHANGED' } });
      }
    }

    return (403, json => []);
}

1;
__END__

=head1 NAME
SOMI::Widgets::API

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
