#!/usr/bin/perl

# утилита генерации шаблона на основе json схемы

use strict;
use warnings;

use JSON;
use Mojo::Template;
use Mojo::Exception qw(check);

use FindBin qw($RealBin);
use lib ($RealBin, "$RealBin/../../../lib/perl");

my $schema_file_path = $ARGV[0];
my $tmpl_file_path   = $ARGV[1];

my $schema;

# грузим описание структуры данных из схемы
{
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

die "Failed to load $schema_file_path" unless defined($schema);

my $mt = Mojo::Template->new;

# уведомляем поток вывода что будем выводить utf-8 последовательности
binmode( STDOUT, ":utf8" );

print $mt->render_file( $tmpl_file_path, $schema );
