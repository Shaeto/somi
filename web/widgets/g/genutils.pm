package genutils;

use strict;
use warnings;

use Scalar::Util qw(looks_like_number);
use Mojo::Util;

sub new {
    my $class = shift;
    my $entry = shift;

    my $self = { _entry => $entry };

    bless $self, ref($class) || $class;

    return $self;
}

# преобразование структуры данных из языка perl в js
sub perl_to_js {
    my $self = shift;
    my $v    = shift;
    return _perl_to_js($v);
}

sub _perl_to_js {
    my $v = shift;

    my $s = '';

    my $r = ref($v);

    if ( !$r || ( $r eq 'SCALAR' ) ) {
        if ( looks_like_number($v) ) {
            $s .= $v;
        }
        else {
            $s .= '"' . $v . '"';
        }
    }
    elsif ( $r eq 'HASH' ) {
        $s .= '{';
        my @a = keys %$v;
        for ( my $i = 0 ; $i < scalar(@a) ; $i++ ) {
            $s .= ',' if $i;
            $s .= '"' . $a[$i] . '":' . _perl_to_js( $v->{ $a[$i] } );
        }
        $s .= '}';
    }
    elsif ( $r eq 'ARRAY' ) {
        $s .= '[';
        for ( my $i = 0 ; $i < scalar(@$v) ; $i++ ) {
            $s .= ',' if $i;
            $s .= _perl_to_js( $v->[$i] );
        }
        $s .= ']';
    }

    return $s;
}

sub getPropertyType {
    my $self = shift;
    my $prop = shift;

    my $type = $prop->{type} // '';

    if ( ref($type) eq 'ARRAY' ) {
        foreach (@$type) {
            if ( $_ ne 'null' ) {
                $type = $_;
                last;
            }
        }
    }
    return $type;
}

# returns tripple (readAllowed, writeAllowed, createAllowed)
sub getPropertyPermissions {
    my $self = shift;
    my $prop = shift;

    return ( 1, 1, 1 )
      if ( !exists( $prop->{readAllowed} ) && !exists( $prop->{writeAllowed} ) && !exists( $prop->{createAllowed} ) );
    my ( $readAllowed, $writeAllowed, $createAllowed ) = ( 0, 0, 0 );

    if ( $prop->{readAllowed} ) {
        $readAllowed = 1;
    }

    if ( $prop->{writeAllowed} ) {
        $writeAllowed = 1;
    }

    if ( $prop->{createAllowed} ) {
        $createAllowed = 1;
    }

    return ( $readAllowed, $writeAllowed, $createAllowed );
}

# возвращает значение свойства по умолчанию
sub viewPropertyDefault {
    my $self = shift;
    my $prop = shift;

    my $def = $prop->{default};
    return unless defined($def);

    my $type = $prop->{type} // '';

    if ( ref($type) eq 'ARRAY' ) {
        foreach (@$type) {
            if ( $_ ne 'null' ) {
                $type = $_;
                last;
            }
        }
    }

    if ($type eq 'string') {
      $def = Mojo::Util::xml_escape '\'' . $def . '\'';
    } elsif ($type eq 'boolean') {
      $def = $def ? '{=!yes!=}' : '{=!no!=}';
    }

    return $def;
}

# подставляет для строки суффикс и префикс необходимый для автоматической локализации в процессе отрисовки страницы
# например hloc('Hello World!') вернёт '{=!' . 'Hello World!' . '!=}'
# а hloc('Hello World!</div>') вернет '{=!' . '@' . 'Hello World!</div>' . '!=}'
sub hloc {
    my $self = shift;
    my $str = shift;

    return unless defined($str);

    # указываем отрисовщику что требуется экранирование спец символов
    return '{=!' . '@' . $str . '!=}' if $str =~ /[\&\<\>\"\']/;

    return '{=!' . $str . '!=}';
}

1;
__END__

=head1 NAME
genutils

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
