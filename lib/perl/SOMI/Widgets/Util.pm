package SOMI::Widgets::Util;

# всякие мелкие утилиты нужные для жизни визуальным компонентам

use strict;
use warnings;

use Scalar::Util qw(looks_like_number);

# преобразование структуры данных из языка perl в js
sub perl_to_js {
    my $v = shift;
    my $params = shift // {};

    my $s = '';

    my $r = ref($v);

    if ( !$r || ($r eq 'SCALAR')) {
        if ( looks_like_number($v) ) {
            $s .= $v;
        }
        else {
            $s .= '"' . $v . '"';
        }
    }
    elsif ( $r eq 'HASH' ) {
        $s .= '{';
        my @a;
        if (exists($params->{ compare })) {
          my $cmp = $params->{ compare };
          @a = sort $cmp keys %$v;
        } else {
          @a = sort { $a cmp $b } keys %$v;
        }

        for (my $i = 0; $i < scalar(@a); $i++) {
            $s .= ',' if $i;
            $s .= '"' . $a[$i]. '":' . perl_to_js( $v->{$a[$i]} );
        }
        $s .= '}';
    }
    elsif ( $r eq 'ARRAY' ) {
        $s .= '[';
        for ( my $i = 0 ; $i < scalar(@$v) ; $i++ ) {
            $s .= ',' if $i;
            $s .= perl_to_js( $v->[$i] );
        }
        $s .= ']';
    }

    return $s;
}

1;
__END__

=head1 NAME
SOMI::Widgets::Util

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
