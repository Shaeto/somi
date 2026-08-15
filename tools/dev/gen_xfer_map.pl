#!/usr/bin/perl

# a special tool for list of transfer syntaxes living in src/classes.cpp
# Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
# 26-12-2024

use strict;
use warnings;

use Data::Dumper;

my $all_syntaxes;
my $all_uids;

# load list of known uids from dcmtk
if ( open FILE, '<:encoding(utf8)', 'dcuid.h' ) {
    while (<FILE>) {
        chomp;
        $all_uids->{$1} = { uid => $2 } if (/^\s*\#define\s+(UID_\w+)\s+\"([\d\.]+)"/);
    }

    close FILE;
}
else {
    die "Failed to open dcuid.h!";
}

# load list of known syntaxes from dcmtk
if ( open FILE, '<:encoding(utf8)', 'dcxfer.h' ) {
    while (<FILE>) {
        chomp;
        $all_syntaxes->{$1} = { xfer => $1 } if (/(EXS_\w+)/);
    }

    close FILE;
}
else {
    die "Failed to open dcxfer.h!";
}

if ( open FILE, '<:encoding(utf8)', 'dcxfer.cc' ) {
    my ( $start_, $buf_ );
    while (<FILE>) {
        chomp;
        next if /^\s*(?:\#ifdef|\#else|\#endif|\/\/)/;
        s/\/\/.*$//g;
        if ($start_) {
            if (/\}/) {
                $start_ = 0;
                $buf_ .= $_;
                if ( $buf_ =~ /UID_/ ) {
                    $buf_ =~ s/^\s+//g;
                    $buf_ =~ s/\s+$//g;
                    $buf_ =~ s/^,?\s*\{\s*//g;
                    $buf_ =~ s/^\s*\{\s*//g;
                    $buf_ =~ s/\s*\},?$//g;

                    #		    $buf_ =~ s/\s*,\s*/,/g;
                    my @x;
                    my @xc = split( //, $buf_ );

                    my ( $word, $word_started, $eword_started, $comma_started ) = ( '', 0, 0, 1 );
                    for ( my $i = 0 ; $i < scalar(@xc) ; $i++ ) {

                        #print $xc[$i] . " - ($word, $word_started, $eword_started, $comma_started)\n";
                        if ($word_started) {
                            if ( $xc[$i] eq ',' ) {
                                push @x, $word;
                                $word          = '';
                                $word_started  = 0;
                                $comma_started = 1;
                            }
                            else {
                                $word .= $xc[$i];
                            }
                        }
                        elsif ($eword_started) {
                            if ( $xc[$i] eq '"' ) {
                                push @x, $word;
                                $word          = '';
                                $eword_started = 0;
                            }
                            else {
                                $word .= $xc[$i];
                            }
                        }
                        elsif ($comma_started) {
                            if ( $xc[$i] eq '"' ) {
                                $comma_started = 0;
                                $eword_started = 1;
                            }
                            elsif ( $xc[$i] =~ /\w/ ) {
                                $comma_started = 0;
                                $word_started  = 1;
                                $word .= $xc[$i];
                            }
                        }
                        else {
                            if ( $xc[$i] eq ',' ) {
                                $comma_started = 1;
                            }
                        }
                    }
                    push( @x, $word ) if ( length($word) );

                    # my ($def_, $name_, $syntax_) = ($x[0], $x[1], $x[2]);

                    #		    print join(':', @x) . "\n";

                    if ( exists( $all_syntaxes->{ $x[2] } ) ) {
                        $all_syntaxes->{ $x[2] }->{name} = $x[1];
                        $all_syntaxes->{ $x[2] }->{def}  = $x[0];

                        if ( exists( $all_uids->{ $x[0] } ) ) {
                            $all_syntaxes->{ $x[2] }->{uid} = $all_uids->{ $x[0] }->{uid};
                        }
                    }
                }
                $buf_ = '';
            }
            else {
                $buf_ .= $_;
            }
        }
        else {
            if (/\{/) {
                $start_ = 1;
                $buf_ .= $_;
            }
        }
    }

    close FILE;
}
else {
    die "Failed to open dcxfer.cc!";
}

my ( $known_codes, $new_codes, @known_codes_seq, @all_codes_seq, @new_codes_seq ) = ( {}, {}, (), (), () );

for ( my $c = ord('0') ; $c <= ord('9') ; $c++ ) {
    push @all_codes_seq, chr $c;
}

for ( my $c = ord('A') ; $c <= ord('Z') ; $c++ ) {
    push @all_codes_seq, chr $c;
}

for ( my $c = ord('a') ; $c <= ord('z') ; $c++ ) {
    push @all_codes_seq, chr $c;
}

foreach ( split( //, '#$%^&*+-.:;<>=?@_{|}()[]' ) ) {
    push @all_codes_seq, $_;
}

# load classes table from product source code
if ( open FILE, '<:encoding(utf8)', '../../src/classes.cpp' ) {
    while (<FILE>) {
        chomp;
        if (/{\s*\'(\w)\',\s*(UID_\w+)[^\w]/) {
            my ( $code, $def ) = ( $1, $2 );

            die "code is not unique!!! ( $code, $def )" if exists( $known_codes->{$code} );

            $known_codes->{$code} = { 'def' => $def };
            push @known_codes_seq, $code;

            my $found_;
            foreach my $key ( keys %{$all_syntaxes} ) {
                my $value = $all_syntaxes->{$key};
                if ( exists( $value->{'def'} ) && $value->{'def'} eq $def ) {
                    die "syntax is not unique!!! ( $code <==> " . $value->{'code'} . ", $def )" if ( exists( $value->{'code'} ) );

                    $value->{'code'} = $code;
                    $found_ = 1;
                }
            }
            if ( !$found_ ) {
                die "Failed to identify owner of code \'$code\'";
            }
        }
    }

    close FILE;
}
else {
    die "Failed to open ../../src/classes.cpp!";
}

#print "Found " . scalar(keys %{$all_syntaxes}) . " syntaxes totally\n";
#print scalar(keys %{$known_codes}) . " known codes\n";

# print Dumper($known_codes);

# print Dumper($all_syntaxes);

# iterate all known transfer syntaxes, check and assign new codes if it necessary
while ( my ( $key, $value ) = each( %{$all_syntaxes} ) ) {
    if ( exists( $value->{'uid'} ) && !exists( $value->{'code'} ) ) {
        my $assigned_ = 0;
        for ( my $i = 0 ; $i < scalar(@all_codes_seq) ; $i++ ) {
            my $code = $all_codes_seq[$i];

            if ( !exists( $known_codes->{"$code"} ) && !exists( $new_codes->{"$code"} ) ) {
                $value->{'code'}      = $code;
                $new_codes->{"$code"} = 1;
                push @new_codes_seq, $code;
                $assigned_ = $code;
                last;
            }
        }
        if ( !$assigned_ ) {
            die "code table is empty! can't assign new code for " . $value->{xfer} . "\n";
        }
    }
}

for ( my $i = 0 ; $i < scalar(@new_codes_seq) ; $i++ ) {
    my $code   = $new_codes_seq[$i];
    my $found_ = 0;
    foreach my $key ( keys %{$all_syntaxes} ) {
        my $value = $all_syntaxes->{$key};

        if ( exists( $value->{'uid'} ) && exists( $value->{'code'} ) && ( $value->{'code'} eq $code ) ) {
            print "    /* " . $value->{'name'} . " */\n";
            print "    { '" . $code . "', " . $value->{'def'} . ", " . $value->{'xfer'} . " },\n";
            $found_ = 1;
            last;
        }
    }
    if ( !$found_ ) {
        die $code . "\n";
    }
}

print "---\n";

for ( my $i = 0 ; $i < scalar(@known_codes_seq) ; $i++ ) {
    my $code   = $known_codes_seq[$i];
    my $found_ = 0;
    foreach my $key ( keys %{$all_syntaxes} ) {
        my $value = $all_syntaxes->{$key};

        if ( exists( $value->{'uid'} ) && exists( $value->{'code'} ) && ( $value->{'code'} eq $code ) ) {
            print "    /* " . $value->{'name'} . " */\n";
            print "    { '" . $code . "', " . $value->{'def'} . ", " . $value->{'xfer'} . " },\n";
            $found_ = 1;
            last;
        }
    }
    if ( !$found_ ) {
        print $code . "\n";
        print Dumper($all_syntaxes);
        die "can't find code\n";
    }
}

# print join ('', @known_codes_seq) . "\n";
# print join ('', @new_codes_seq) . "\n";
#print Dumper($all_syntaxes);
