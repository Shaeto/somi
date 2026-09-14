package SOMI::Locale;

# данный модуль обеспечивает перевод текстовых сообщений в соответствии с выбранным языком

use strict;
use warnings;

use POSIX qw( setlocale );
use Locale::Messages qw();

use SOMI::Lib;
use SOMI::Const;

# технический режим для разработчика
# если != 0 библиотека будет осуществлять захват всех проходящих текстов
# и сброс результата в /run/somi/somi_i18n.json
our ($capture, $captured_data) = (0, undef);

my ($locale_initialized, $capture_initialized);

sub initLocale {
    my $localeID = shift // _getUserLocale();
    if ( !defined($locale_initialized) || $locale_initialized ne $localeID) {
        my $domainName = shift // 'somi';
        my $domainPath = shift;
        POSIX::setlocale( Locale::Messages::LC_MESSAGES, $localeID );
        Locale::Messages::textdomain($domainName);
        Locale::Messages::bindtextdomain($domainName, $domainPath) if defined($domainPath);
        Locale::Messages::bind_textdomain_codeset($domainName, 'utf-8');
        Locale::Messages::bind_textdomain_filter($domainName, \&Locale::Messages::turn_utf_8_on);

        $locale_initialized = $localeID;
    }

    if ($capture && !$capture_initialized) {
        require JSON;
        require SOMI::Utils::File;

        eval {
          my $s = SOMI::Utils::File::get_text('/run/somi/somi_i18n.json');
          if (defined($s) && length($s)) {
            my $json = JSON->new->allow_nonref;
            $captured_data = $json->decode( $s );
          }
        };

        $captured_data = {} unless ref($captured_data) eq 'HASH';

        $capture_initialized = 1;
    }

    return 1;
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

# перевод сообщения
sub gettext {
    my $text = $_[0];

    return '' unless defined $text && length($text) > 0;

    initLocale unless defined($locale_initialized);

    if ($capture_initialized) {
        $captured_data->{$text} = 1;
    }

    return Locale::Messages::gettext($text);
}

sub ngettext {
    my $msgid = $_[0];
    my $msgid_plural = $_[1];
    my $count = $_[2];

    return '' unless defined $msgid && length($msgid) > 0;

    initLocale unless defined($locale_initialized);

    return Locale::Messages::ngettext($msgid, $msgid_plural, $count);
}

# перевод всех сообщений помеченных в тексте ограничивающими тегами {=! !=}
sub gettexts {
    my $text = $_[0];

    return '' unless defined $text && length($text) > 0;

    while ( $text =~ /\{=!(.*?)!=\}/ ) {
        my $pos = $-[0];

        last unless defined($pos);

        my $str = $1;

        my $new_str = SOMI::Locale::gettext($str);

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

END {
    if ($capture_initialized) {
        require JSON;
        my $json = JSON->new->allow_nonref;
        if (open(my $fh, '>:encoding(UTF-8)', '/run/somi/somi_i18n.json')) {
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
