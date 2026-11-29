package SOMI::Locale;

# данный модуль обеспечивает перевод текстовых сообщений в соответствии с выбранным языком

use strict;
use warnings;

use v5.14;
use base 'Locale::Maketext::Gettext';

use SOMI::Lib;
use SOMI::Const;

# модуль для русского языка
package SOMI::Locale::ru {
    use strict;
    use warnings;
    use base 'SOMI::Locale';
    BEGIN { $INC{'SOMI/Locale/ru.pm'} = __FILE__; }
}

# резервный модуль если нужного языка нет
package SOMI::Locale::en {
    use strict;
    use warnings;
    use base 'SOMI::Locale';
    BEGIN { $INC{'SOMI/Locale/en.pm'} = __FILE__; }

    sub gettext {
        my $self = shift;
        my $text = shift;
        return $text;
    }

    sub ngettext {
        my $self         = shift;
        my $msgid        = $_[0];
        my $msgid_plural = $_[1];
        my $count        = $_[2];

        return '' unless defined $msgid && length($msgid) > 0;
        return $msgid unless defined($msgid_plural) && defined($count);
        return $msgid if $count == 1;
        return $msgid_plural;
    }
}

# технический режим для разработчика
# если != 0 библиотека будет осуществлять захват всех проходящих текстов
# и сброс результата в /run/somi/somi_i18n.json
our ( $capture, $captured_data ) = ( 0, undef );

my ( %locales, $capture_initialized );

# опциональная предварительная загрузка локалей в кэш
sub preloadLocales {
    my @langs = @_; # например: ('ru', 'en', 'de')

    for my $lang (@langs) {
        initLocale($lang);
    }

    # Инициализируем capture тоже на старте, чтобы не дергать диск в воркерах
    _init_capture() if $capture && !$capture_initialized;
}

# получение ссылки на объект локали по идентификатору
sub initLocale {
    my $localeID = shift // _getUserLocale();
    my $lang;

    # читаем имя языка из идентификатора локали
    if ( $localeID =~ /^([a-z]{2,3})(?:[_.\-@]|$)/ ) {
        $lang = $1;
    }
    return undef unless defined($lang) && length($lang);

    # уже есть в кэше ?
    my $lh = $locales{$lang};
    return $lh if defined($lh);

    # нет, создаем
    $lh = SOMI::Locale->get_handle($lang);
    return undef unless defined($lh);
    $lh->bindtextdomain('somi');
    $lh->textdomain('somi');
    #$lh->encoding('UTF-8');
    $lh->encoding(undef);
    $locales{$lang} = $lh;

    _init_capture() if $capture && !$capture_initialized;

    return $lh;
}

# все текстовые сообщения проекта выводятся в кодировке utf-8
sub charset {
    return 'UTF-8';
}

# язык продукта по умолчанию
sub language {
    return 'ru';
}

# страна по умолчанию
sub country {
    return 'RU';
}

sub _prepare_message {
    my ($self, $str) = @_;

    return $str unless defined($str) && length($str);

    $str =~ s/~/~~/g;
    $str =~ s/([\[\]])/~$1/g;

    return $str;
}

# перевод сообщения
sub gettext {
    my $self = shift;
    my $text = shift;

    return '' unless defined $text && length($text) > 0;

    if ($capture_initialized) {
        $captured_data->{$text} = 1;
    }

    return $self->maketext( $self->_prepare_message($text), @_ );
}

sub ngettext {
    my $self         = shift;
    my $msgid        = $_[0];
    my $msgid_plural = $_[1];
    my $count        = $_[2];

    return '' unless defined $msgid && length($msgid) > 0;

    return $self->quant( $count, $self->_prepare_message($msgid), $self->_prepare_message($msgid_plural) );
}

# перевод всех сообщений помеченных в тексте ограничивающими тегами {=! !=}
sub gettexts {
    my $self = shift;
    my $text = shift;

    return '' unless defined $text && length($text) > 0;

    while ( $text =~ /\{=!(.*?)!=\}/ ) {
        my $pos = $-[0];

        last unless defined($pos);

        my $str = $1;

        my $new_str = $self->gettext( $str, @_ );

        substr( $text, $pos, length($str) + 6 ) = $new_str;
    }

    return $text;
}

# получить список языков существующих переводов продукта
sub getLocaleArray {
    my $loc_array = $_[0];

    if ( -e SOMI::Const::SHARE_PATH . "/somi.lng" ) {
        require XML::Simple;

        my $simple = XML::Simple->new();
        my $data   = $simple->XMLin( SOMI::Const::SHARE_PATH . '/somi.lng', KeyAttr => { languages => 'language' } );

        my $languages = $data->{languages}->{language};

        $loc_array = $data->{languages}->{language};
    }
    $_[0] = $loc_array;

    return 1;
}

# код локализации по умолчанию
sub _getUserLocale {
    return SOMI::Locale::language . '_' . SOMI::Locale::country . '.' . SOMI::Locale::charset;
}

sub _init_capture {
    require JSON;
    require SOMI::Utils::File;

    eval {
        my $s = SOMI::Utils::File::get_text('/run/somi/somi_i18n.json');
        if ( defined($s) && length($s) ) {
            my $json = JSON->new->allow_nonref;
            $captured_data = $json->decode($s);
        }
    };
    $captured_data = {} unless ref($captured_data) eq 'HASH';
    $capture_initialized = 1;
}

END {
    if ($capture_initialized) {
        require JSON;
        my $json = JSON->new->allow_nonref;
        if ( open( my $fh, '>:encoding(UTF-8)', '/run/somi/somi_i18n.json' ) ) {
            print $fh $json->encode($captured_data);
            close $fh;
        }
    }
}

1;
__END__

=head1 NAME
SOMI::Locale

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
