#!/usr/bin/perl

# утилита обработки шаблоном json схемы

use strict;
use warnings;

use File::Basename;
use Getopt::Long;
use JSON;
use Mojo::Template;

push @INC, dirname(__FILE__);

my ( $output_file, %mt_args );

GetOptions(
    '-o=s'   => \$output_file,
    'arg=s%' => sub { push( @{ $mt_args{ $_[1] } }, $_[2] ) }
);

my $tmpl_file_path   = $ARGV[0];

my $schemas = [];

# грузим все предоставленные схемы скаляров и таблиц
if ( exists( $mt_args{schema} ) && scalar( @{ $mt_args{schema} } ) ) {
    my $schema_file_paths = $mt_args{schema};

    foreach my $schema_file_path (@$schema_file_paths) {

        die "Missing schema file $schema_file_path" unless -f $schema_file_path;

        # грузим описание структуры данных из схемы
        my $ft_json = JSON->new->allow_nonref;

        if ( open( my $fh, '<:encoding(UTF-8)', $schema_file_path ) ) {
            my $ft_doc;

            while (<$fh>) {
                $ft_doc .= $_;
            }

            my $schema = $ft_json->decode($ft_doc);

            die "Failed to load $schema_file_path" unless defined($schema);
            push @$schemas, $schema;

            close $fh;
        }
    }
}

my $mt = Mojo::Template->new;

if ( length($output_file) ) {
    open( my $fh, '>:encoding(UTF-8)', $output_file ) or die "Can't open > $output_file: $!";
    print $fh $mt->render_file( $tmpl_file_path, $schemas, \%mt_args );
    close($fh);
}
else {
    # уведомляем поток вывода что будем выводить utf-8 последовательности
    binmode( STDOUT, ":utf8" );

    print $mt->render_file( $tmpl_file_path, $schemas, \%mt_args );
}
