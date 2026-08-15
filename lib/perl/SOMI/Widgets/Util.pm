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
