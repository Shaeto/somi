#!/usr/bin/perl

# утилита генерации шаблона на основе json или yaml схемы

use strict;
use warnings;

use JSON;
use YAML::XS;
use Mojo::Template;

my $schema_file_path = $ARGV[0];
my $tmpl_file_path   = $ARGV[1];

my $schema;

# грузим описание структуры данных из схемы
{
    if ( $schema_file_path =~ /\.yaml$/ ) {
        $schema = YAML::XS::LoadFile $schema_file_path;
    }
    else {
        my $ft_json = JSON->new->allow_nonref;

        if ( open( my $fh, '<:encoding(UTF-8)', $schema_file_path ) ) {
            my $ft_doc;

            while (<$fh>) {
                $ft_doc .= $_;
            }

            $schema = $ft_json->decode($ft_doc);

            close $fh;
        }
    }
}

die "Failed to load $schema_file_path" unless defined($schema);

my $mt = Mojo::Template->new;

# уведомляем поток вывода что будем выводить utf-8 последовательности
binmode( STDOUT, ":utf8" );

print $mt->render_file( $tmpl_file_path, $schema );
