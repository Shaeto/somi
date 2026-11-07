package SOMI::CLI::Parser;

use strict;
use warnings;

# автомат разбора параметров команд SOMI CLI
# TODO: разумно переделать на Parse::Yapp

#### Class Methods ####

sub new {
    my $class = shift;

    my $self = {};

    bless $self, ref $class || $class;
    return $self;
}

# функция разбора параметров CLI
# возвращает пару (массив имен и значений, описание ошибки)
# если описание ошибки == undef то всё прошло удачно
# в массиве последовательно идут <имя>, <значение>
sub params {
    my $self  = shift;
    my $input = shift;

    my @chars = split( //, $input );

    # первичное состояние автомата разбора - сборка пробелов перед именем
    my $state = 0;

    # массив для хранения результатов разбора
    my @r;

    # рабочие переменные
    my ( $name, $value, $array, $start_pos, $stop_pos, $subcmd_cnt ) = ( '', undef, [], -1, -1, 1 );

    my $chars_len = scalar(@chars);

    # <= поставлен осознанно
    for ( my $i = 0 ; $i <= $chars_len ; $i++ ) {
        my $c;

        if ( $i == $chars_len ) {

            # подставляем дополнительный разделитель в конце чтобы завершить все состояния
            $c = ' ';
        }
        else {
            $c = $chars[$i];
        }

        if ( $state == 0 ) {

            # сборка пробелов перед именем
            next if $c =~ /\s/;
            $state = 1;
            $start_pos = $i;
        }

        if ( $state == 1 ) {

            if ( $c eq '(' ) {
                return ( \@r, "wrong character $c in name $name" ) if defined($name) && length($name);

                # начало безымянного массива значений
                $state = 2;
                $i--;
                next;
            }

            if ( $c eq '[' ) {
                return ( \@r, "wrong character $c in name $name" ) if defined($name) && length($name);

                # начало подкоманды
                $state = 4;
                next;
            }

            # сборка имени
            if ( $c =~ /[\w\.\-]/ ) {
                $name .= $c;
                next;
            }
            if ( $c eq '=' ) {

                # у нас name=value, переключаемся на определение разновидности значения
                $state = 2;
                next;
            }

            if ( $c =~ /\s/ ) {

                # безымянное значение

                $stop_pos = $i - 1;
                push @r, [ 'value', '', $name, $start_pos, $stop_pos ];
                $name  = '';
                $value = '';

                # переходим в первичное состояние сборки пробелов перед именем
                $state = 0;
                next;
            }

            # попался недопустимый символ - возвращаем текущий результат и ошибку
            return ( \@r, "wrong character $c in name" );
        }

        if ( $state == 2 ) {

            # определение типа разновидности значения параметра - скаляр или массив
            if ( $c eq '(' ) {

                # массив начался !
                $array = [];
                $value = undef;
                $state = 3;
                next;
            }
            if ( $c =~ /(\@|\"|\'|[\w\.\-\+:\/\\\*<>!\?%\^\$&#\{\}])/u ) {

                # похоже на начало скалярной величины
                # вызываем метод разбора
                ( $value, $i ) = $self->_parse_value( \@chars, $i );
                return ( \@r, "wrong character \"$chars[$i]\" value of parameter $name" ) unless defined($value);
                $stop_pos = $i;
                push @r, [ 'key_value', $name, $value, $start_pos, $stop_pos ];
                $name  = '';
                $value = '';

                # переходим в первичное состояние сборки пробелов перед именем
                $state = 0;
                next;
            }
            return ( \@r, "wrong character $c in value" );
        }

        if ( $state == 3 ) {

            # сборка массива
            if ( $c eq ')' ) {

                # конец массива
                $stop_pos = $i;
                push @$array, $value if defined($value);
                push @r, [ 'key_array', $name, $array, $start_pos, $stop_pos ];
                $array = undef;
                $name  = '';
                $value = '';

                # переходим в первичное состояние сборки пробелов перед именем
                $state = 0;
                next;
            }
            next if $c =~ /\s/;
            if ( $c eq ',' ) {
                push @$array, $value // '';
                $value = '';
                next;
            }
            ( $value, $i ) = $self->_parse_value( \@chars, $i );
            return ( \@r, "wrong character $chars[$i] in value of parameter $name" ) unless defined($value);
            next;
        }

        if ( $state == 4 ) {
            # сборка подкоманды
            if ( $c eq '[' && ( $i > 0 && $chars[$i-1] ne '\\' ) ) {
                $subcmd_cnt++;
                next;
            }
            if ( $c eq ']' && ( $i > 0 && $chars[$i-1] ne '\\' ) ) {
                $subcmd_cnt--;
                if ($subcmd_cnt == 0) {
                    $stop_pos = $i;
                    push @r, [ 'sub', $name, $value, $start_pos, $stop_pos ];
                    $array = undef;
                    $name  = '';
                    $value = '';

                    # переходим в первичное состояние сборки пробелов перед именем
                    $state = 0;
                }
                next;
            }
            $value .= $c;
            next;
        }
    }

    return ( \@r, undef );
}

# внутренний метод для распознавания значения параметра в массиве символов
sub _parse_value {
    my $self  = shift;
    my $input = shift;
    my $index = shift;

    my ( $value, $state, $raw_prefix_start, $raw_prefix, $raw_suffix ) = ( '', 0, -1, '', '' );

    my $i = $index;

    for ( ; $i < scalar(@$input) ; $i++ ) {
        my $c = $input->[$i];
        if ( $state == 0 ) {

            # ожидание начала значения - это может быть
            # 1. raw string (см https://en.cppreference.com/cpp/language/string_literal)
            # 2. @<имя файла>
            # 3. начало строки " или '
            # 4. сразу первый разрешенный символ для незакавыченного значения
            if ( $c eq 'R' ) {

                # переходим в режим ожидания конца префикса raw string
                $raw_prefix       = $c;
                $raw_prefix_start = $i;
                $state            = 5;
                next;
            }
            if ( $c eq '@' ) {
                $value .= $c;
                $state = 1;
                next;
            }
            $state = 1;
        }

        if ( $state == 1 ) {

            # ожидание начала значения фаза 2 - " или ' или сразу первый разрешенный символ
            if ( $c eq '"' ) {
                $value .= $c;
                $state = 2;
                next;
            }
            if ( $c eq '\'' ) {
                $value .= '"';
                $state = 4;
                next;
            }
            if ( $c =~ /[\w\.,\-\+:\/\\\*<>!@\?%\^\$&#\{\}=]/u ) {
                $value .= $c;
                $state = 3;
                next;
            }
            return ( undef, $i );
        }

        if ( $state == 2 ) {

            # ожидание конца закавыченного "" значения
            if ( $c eq '\\' ) {

                # следующий пропускаем тоже
                $i++;
                next;
            }
            if ( $c eq '"' ) {
                $value .= '"';
                return ( $value, $i );
            }
            if ( $c =~ /[ \w\.,\-\+:\/\\\*<>!@\?%\^\$&#\{\}=]/u ) {
                $value .= $c;
                next;
            }
            return ( undef, $i );
        }

        if ( $state == 3 ) {

            # незакавыченная строка, пробелы не разрешены
            if ( $c =~ /[\w\.\-\+:\/\\\*<>!@\?%\^\$&#\{\}=]/u ) {
                $value .= $c;
                next;
            }
            return ( $value, $i - 1 ) if $c eq ',' || $c eq ')' || $c =~ /\s/;
            return ( undef,  $i );
        }

        if ( $state == 4 ) {

            # ожидание конца закавыченного '' значения
            if ( $c eq '\\' ) {

                # следующий пропускаем тоже
                $i++;
                next;
            }
            if ( $c eq '\'' ) {
                $value .= '"';
                return ( $value, $i );
            }
            if ( $c =~ /[ \w\.,\-\+:\/\\\*<>!@\?%\^\$&#\{\}=]/u ) {
                $value .= $c;
                next;
            }
            return ( undef, $i );
        }

        if ( $state == 5 ) {

            # ожидание префикса raw string R"<...>(
            $raw_prefix .= $c;
            if ( $c !~ /[\"\w\(]/ || length($raw_prefix) > 18 ) {

                # слишком длинный префикс или неправильный символ, прекращаем ждать
                $value = 'R';
                $i     = $raw_prefix_start;

                # переходим к автомату сборки незакавыченной строки
                $state = 3;
                next;
            }
            if ( $raw_prefix =~ /^R\"(\w*)\($/ ) {
                $raw_suffix = ")$1\"";

                # переходим к автомату ожидания суффикса raw string
                $state = 6;
                next;
            }
        }

        if ( $state == 6 ) {

            # ожидание суффикса raw string )<...>"
            $value .= $c;
            if ( length($value) >= length($raw_suffix) && substr( $value, -length($raw_suffix) ) eq $raw_suffix ) {
                return ( substr( $value, 0, length($value) - length($raw_suffix) ), $i );
            }
            if ( ( $i + 1 ) == scalar(@$input) ) {

                # конец уж близок а суффикса всё нет...
                $value = 'R';
                $i     = $raw_prefix_start;

                # переходим к автомату сборки незакавыченной строки
                $state = 3;
                next;
            }
            next;
        }
    }

    return ( $value, $i );
}

1;

__END__

=head1 NAME
SOMI::CLI::Parser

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
