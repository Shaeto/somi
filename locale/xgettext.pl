#!/usr/bin/perl

# поиск по исходникам текстовых сообщений для базы локализации продукта

use strict;
use warnings;

use JSON;
use YAML::XS;
use File::Find;

use SOMI::Utils::File;

my $sources = {
    folder => [qw (web/ .mt web/ .pm web/ widget.yaml lib/perl/SOMI/ .pm)],
    schema => [
        qw(scalars
          aeACLTable
          aeLocalTable
          aeRemoteTable
          automationTable
          certificateTable
          clientAccountTable
          cryptoKeyTable
          groupAccessTable
          hl7ACLTable
          hl7RemoteTable
          hl7RouteTable
          hl7ServiceTable
          incomingCallTable
          metricCatalogTable
          metricValuesTable
          oauthAccessTable
          priorTable
          proxyTable
          routeTable
          statKeyTable
          storageTable
          userAccountTable
          vnaStudyCompressionTable
          vnaStudyRetentionTable
          workerTable
        )
    ]
};

# преобразование строки в формат требуемый для PO/POT
sub quote {
    my $str = shift(@_);
    return ('') if ( !length($str) );

    # \t is a tab
    $str =~ s/(?<!\\)\\(?!t)/\\\\/g;
    $str =~ s/(?<!\\)"/\\"/g;
    $str =~ s/(?<!\\)\n/\\n/g;
    return ( sprintf( '%s', $str ) );
}

my $messages = {};

sub parse_menu {
    my $file_name = shift;
    my $menu      = shift;

    foreach my $mi (@$menu) {
        next unless ref($mi) eq 'HASH';

        my $text = $mi->{name};

        if ( defined($text) && length($text) ) {
            my $line = 0;
            $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

            $messages->{$text}->{src}->{$file_name} = [ $line + 1 ] unless exists( $messages->{$text}->{src}->{$file_name} );

            #                push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
        }

        my $m = $mi->{menu};
        parse_menu( $file_name, $m ) if defined($m);
    }
}

sub parse_yaml {
    my $file_name = shift;

    my $s = SOMI::Utils::File::get_binary($file_name);

    return unless defined($s);

    my $y = YAML::XS::Load $s;

    if ( ref($y) eq 'HASH' && exists( $y->{widget} ) ) {
        if ( ref( $y->{widget} ) eq 'HASH' ) {

            # описание для одного элемента
            my $text = $y->{widget}->{title};
            if ( defined($text) && length($text) ) {
                my $line = 0;
                $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

                $messages->{$text}->{src}->{$file_name} = [ $line + 1 ] unless exists( $messages->{$text}->{src}->{$file_name} );

                #                push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
            }

            my $menu = $y->{widget}->{menu};
            parse_menu( $file_name, $menu ) if defined($menu);
        }
        elsif ( ref( $y->{widget} ) eq 'ARRAY' ) {

            # описание нескольких элементов
            foreach my $wi ( @{ $y->{widget} } ) {
                my $text = $wi->{title};
                if ( defined($text) && length($text) ) {
                    my $line = 0;
                    $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

                    $messages->{$text}->{src}->{$file_name} = [ $line + 1 ]
                      unless exists( $messages->{$text}->{src}->{$file_name} );

                    #                    push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
                }
                my $menu = $wi->{menu};
                parse_menu( $file_name, $menu ) if defined($menu);
            }
        }
    }

}

sub parse_json {
    my $file_name = shift;

    my $s = SOMI::Utils::File::get_text($file_name);

    return unless defined($s);

    my $ft_json = JSON->new->allow_nonref;

    my $schema = $ft_json->decode($s);

    return unless defined($schema);

    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;

    foreach my $name ( keys %{ $schema->{properties} } ) {
        next if $schema->{properties}->{$name}->{hide};

        my $text = $schema->{properties}->{$name}->{title};
        if ( defined($text) && length($text) ) {
            my $line = 0;
            $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

            $messages->{$text}->{src}->{$file_name} = [ $line + 1 ] unless exists( $messages->{$text}->{src}->{$file_name} );

            #                    push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
        }

        $text = $schema->{properties}->{$name}->{description};
        if ( defined($text) && length($text) ) {
            my $line = 0;
            $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

            $messages->{$text}->{src}->{$file_name} = [ $line + 1 ] unless exists( $messages->{$text}->{src}->{$file_name} );

            #                    push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
        }

        $text = $schema->{properties}->{$name}->{units};
        if ( defined($text) && length($text) ) {
            my $line = 0;
            $messages->{$text} = { src => {} } unless exists( $messages->{$text} );

            $messages->{$text}->{src}->{$file_name} = [ $line + 1 ] unless exists( $messages->{$text}->{src}->{$file_name} );

            #                    push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
        }
    }
}

sub parse_file {
    my $file_name = shift;

    my $s = SOMI::Utils::File::get_text($file_name);

    return unless defined($s);

    my ( $start_pos, $line ) = ( 0, 1 );
    while ( ( my $pos = index( $s, '{=!', $start_pos ) ) >= 0 ) {
        my $end_pos = index( $s, '!=}', $pos + 3 );
        last unless $end_pos >= 0;

        my $text = substr $s, $pos + 3, ( $end_pos - $pos - 3 );
        my $len  = length($text);

        $start_pos = $end_pos + 3;

        next unless $len;
        next if $text =~ /^(?:\'|\")\s*\./ || $text =~ /^(?:\'|\").*(?:\'|\")$/s || $text =~ /\<\%/;

        my $line = () = substr( $s, 0, $end_pos ) =~ /\n/g;

        next if $text =~ /^\s*$/;

        # первый @ - это указатель на необходимость экранировки символов строки при отрисовке
        $text = substr($text, 1) if substr($text, 0, 1) eq '@';

        $messages->{$text}                      = { src => {} } unless exists( $messages->{$text} );
        $messages->{$text}->{src}->{$file_name} = []            unless exists( $messages->{$text}->{src}->{$file_name} );

        push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
    }

    ( $start_pos, $line ) = ( 0, 1 );
    while ( ( my $pos = index( $s, '->gettext', $start_pos ) ) >= 0 ) {
        $start_pos = $pos + 1;

        my $ss = substr( $s, $pos + 9 );

        next
          unless $ss =~ /^\s*\'([^\']*)\'/
          || $ss     =~ /^\s*\"([^\"]*)\"/
          || $ss     =~ /^\s*\(\s*\"([^\"]*)\"\s*\)/
          || $ss     =~ /^\s*\(\s*\'([^\']*)\'\s*\)/;

        my $text = $1;
        my $len  = length($text);

        my $end_pos = $pos + length($&) + 9;

        $start_pos = $end_pos;

        next unless $len;
        next if $text =~ /^(?:\'|\")\s*\./ || $text =~ /\<\%/;

        my $line = () = substr( $s, 0, $end_pos ) =~ /\n/g;

        next if $text =~ /^\s*$/;

        $messages->{$text}                      = { src => {} } unless exists( $messages->{$text} );
        $messages->{$text}->{src}->{$file_name} = []            unless exists( $messages->{$text}->{src}->{$file_name} );

        push @{ $messages->{$text}->{src}->{$file_name} }, $line + 1;
    }

    ( $start_pos, $line ) = ( 0, 1 );
    while ( ( my $pos = index( $s, '->ngettext', $start_pos ) ) >= 0 ) {
        $start_pos = $pos + 1;

        my $ss = substr( $s, $pos + 10 );

        next
          unless $ss =~ /^\s*\'([^\']*)\'\s*,\s*\'([^\']*)\'\s*,/
          || $ss     =~ /^\s*\"([^\"]*)\"\s*,\s*\"([^\"]*)\"\s*,/
          || $ss     =~ /^\s*\(\s*\"([^\"]*)\"\s*,\s*\"([^\"]*)\"\s*,/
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
                    if ( $file_name =~ /\.yaml$/ ) {
                        parse_yaml($file_name);
                    }
                    elsif ( $file_name =~ /\.json$/ ) {
                        parse_json($file_name);
                    }
                    else {
                        parse_file($file_name);
                    }
                }
            }
        },
        (@find_dirs)
    );
}

for ( my $i = 0 ; $i < scalar( @{ $sources->{folder} } ) ; $i += 2 ) {
    parse_src( $sources->{folder}->[$i], $sources->{folder}->[ $i + 1 ] );
}

for ( @{ $sources->{schema} } ) {
    my $file_name = 'schemas/' . $_ . '.json';
    parse_json($file_name);
}

binmode( STDOUT, ":utf8" );

print << 'EOF';
msgid ""
msgstr ""
"Language: en\n"
"Content-Type: text/plain; charset=utf-8\n"

EOF

foreach my $msgid ( sort keys %$messages ) {
    my $msgid_plural = $messages->{$msgid}->{plural};

    foreach my $src ( sort keys %{ $messages->{$msgid}->{src} } ) {
        foreach my $line ( @{ $messages->{$msgid}->{src}->{$src} } ) {
            print "#: $src:$line\n";
        }
    }
    print sprintf( '%s "%s"', 'msgid', quote($msgid) );
    print "\n";
    if (defined($msgid_plural)) {
      print sprintf( '%s "%s"', 'msgid_plural', quote($msgid_plural) );
      print "\n";
    }

    my $msgstr = '';

    if (defined($msgid_plural)) {
        print sprintf( '%s "%s"', 'msgstr[0]', $msgstr );
    } else {
        print sprintf( '%s "%s"', 'msgstr', $msgstr );
    }
    print "\n";
    print "\n";
}
