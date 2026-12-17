package SOMI::Widgets::Util;

# всякие мелкие утилиты нужные для жизни визуальным компонентам

use strict;
use warnings;

use Scalar::Util qw(looks_like_number);

# Вспомогательная функция экранирования строк для JS
sub escape_js_string {
    my ($str) = @_;
    return '' unless defined $str;

    $str =~ s/\\/\\\\/g;             # Обратный слэш (обязательно первым!)
    $str =~ s/"/\\"/g;               # Двойная кавычка
    $str =~ s/\n/\\n/g;              # Перевод строки
    $str =~ s/\r/\\r/g;              # Возврат каретки
    $str =~ s/\t/\\t/g;              # Табуляция
    $str =~ s/\x{2028}/\\u2028/g;    # Разделитель строк Unicode (ломает старый JS)
    $str =~ s/\x{2029}/\\u2029/g;    # Разделитель абзацев Unicode
    $str =~ s/<\//<\\\//g;           # Защита от </script> при вставке в HTML

    return $str;
}

# Преобразование структуры данных из языка perl в js
sub perl_to_js {
    my $v      = shift;
    my $params = shift // {};
    my $level = shift // 0;

    return 'null' unless defined $v;

    my $r = ref($v);
    $v = $$v if $r eq 'SCALAR';    # Разыменовываем, если передана ссылка на скаляр

    if ( !$r || $r eq 'SCALAR' ) {
        if ( looks_like_number($v) ) {

            # Убираем лишние пробелы/переносы, т.к. looks_like_number(" 42\n") == 1
            $v =~ s/^\s+|\s+$//g;
            return $v;
        }
        return '"' . escape_js_string($v) . '"';
    }
    elsif ( $r eq 'HASH' ) {
        my $cmp;
        # сортировку переданную клиентом используем только на первом уровне
        if ($level == 0 && exists($params->{compare})) {
            $cmp = sub { return $params->{compare}->($a, $b, $level); };
        } else {
            $cmp = sub { $a cmp $b };
        }
        my @keys = sort $cmp keys %$v;

        my @pairs = map { '"' . escape_js_string($_) . '":' . perl_to_js( $v->{$_}, $params, $level + 1 ) } @keys;

        return '{' . join( ',', @pairs ) . '}';
    }
    elsif ( $r eq 'ARRAY' ) {
        my @items = map { perl_to_js( $_, $params, $level + 1 ) } @$v;
        return '[' . join( ',', @items ) . ']';
    }

    return 'null';
}

# экранирование кавычек строки чтобы можно было
# ее использовать в сгенерированных перловых шаблонах
sub escape_perl_string {
    my ($s) = @_;
    $s =~ s/\\/\\\\/g;    # Сначала экранируем обратные слэши
    $s =~ s/'/\\'/g;      # Затем одинарные кавычки
    return "'$s'";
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
