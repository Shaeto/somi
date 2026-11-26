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
        $res->cookies({ name => 'SomiSigninLocale', value => $code, secure => 1 });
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
