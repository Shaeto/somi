#!/usr/bin/perl

# поиск по исходникам текстовых сообщений для базы локализации продукта
# версия для web ui приложения

use strict;
use warnings;

use JSON;
use File::Find;

use SOMI::Utils::File;

my $sources = {
    folder => [qw (web/ .mt web/ .mjs)]
};

my $messages = {};

sub parse_file {
    my $file_name = shift;

    my $s = SOMI::Utils::File::get_text($file_name);

    return unless defined($s);

    my ( $start_pos, $line ) = ( 0, 1 );

    ( $start_pos, $line ) = ( 0, 1 );
    while ( ( my $pos = index( $s, '.gettext', $start_pos ) ) >= 0 ) {
        $start_pos = $pos + 1;

        my $ss = substr( $s, $pos + 8 );

        next
          unless $ss     =~ /^\s*\(\s*\"([^\"]*)\"\s*\)/
          || $ss     =~ /^\s*\(\s*\'([^\']*)\'\s*\)/;

        my $text = $1;
        my $len  = length($text);

        my $end_pos = $pos + length($&) + 9;

        $start_pos = $end_pos;

        next unless $len;
        next if $text =~ /^(?:\'|\")\s*\./ || $text =~ /\<\%/;

        my $line = () = substr( $s, 0, $end_pos ) =~ /\n/g;

        $messages->{$text}                      = { src => {} } unless exists( $messages->{$text} );
        $messages->{$text}->{src}->{$file_name} = []            unless exists( $messages->{$text}->{src}->{$file_name} );

        push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
    }

    ( $start_pos, $line ) = ( 0, 1 );
    while ( ( my $pos = index( $s, '.ngettext', $start_pos ) ) >= 0 ) {
        $start_pos = $pos + 1;

        my $ss = substr( $s, $pos + 9 );

        next
          unless $ss     =~ /^\s*\(\s*\"([^\"]*)\"\s*,\s*\"([^\"]*)\"\s*,/
          || $ss     =~ /^\s*\(\s*\'([^\']*)\'\s*,\s*\'([^\']*)\'\s*,/;

        my $msgid = $1;
        my $msgid_plural = $2;
        my $len  = length($msgid);

        my $end_pos = $pos + length($&) + 10;

        $start_pos = $end_pos;

        next unless $len;
        next if $msgid =~ /^(?:\'|\")\s*\./ || $msgid =~ /\<\%/;

        my $line = () = substr( $s, 0, $end_pos ) =~ /\n/g;

        $messages->{$msgid}                      = { plural => $msgid_plural, src => {} } unless exists( $messages->{$msgid} );
        $messages->{$msgid}->{src}->{$file_name} = []            unless exists( $messages->{$msgid}->{src}->{$file_name} );

        push @{ $messages->{$msgid}->{src}->{$file_name} }, $line + 1;
    }
}

sub parse_src {
    my $path = shift;
    my $ext  = shift;

    my @find_dirs;

    push @find_dirs, $path;

    find(
        {
            follow   => 1,
            no_chdir => 1,
            wanted   => sub {
                my $file_name = $File::Find::name;
                if ( $file_name =~ /${ext}$/ && -e $file_name ) {
                    parse_file($file_name);
                }
            }
        },
        (@find_dirs)
    );
}

my $src_locale_data = {};

{
    my $s = SOMI::Utils::File::get_text($ARGV[0]);
    $src_locale_data = JSON->new->allow_nonref->decode($s);
}
$src_locale_data->{ i18n } = {} unless exists($src_locale_data->{ i18n });

for ( my $i = 0 ; $i < scalar( @{ $sources->{folder} } ) ; $i += 2 ) {
    parse_src( $sources->{folder}->[$i], $sources->{folder}->[ $i + 1 ] );
}

foreach my $msgid ( sort keys %$messages ) {
    my $msgid_plural = $messages->{$msgid}->{plural};

    $src_locale_data->{ i18n }->{ $msgid } = '' unless exists($src_locale_data->{ i18n }->{ $msgid });
    $src_locale_data->{ i18n }->{ $msgid_plural } = [] unless !defined($msgid_plural) || !length($msgid_plural) || exists($src_locale_data->{ i18n }->{ $msgid_plural });
}

binmode( STDOUT, ":utf8" );

print JSON->new->pretty->canonical->encode($src_locale_data);
