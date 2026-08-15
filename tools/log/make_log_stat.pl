#!/usr/bin/perl

use strict;
use warnings;

use SOMI::Lib;

use v5.10;

use strict;
use SOMI::Conf::DB;
use SOMI::Log::History;
use Data::Dumper;

my ( $db, $db_error ) = SOMI::Conf::DB->connect;
die "Failed to connect database: $db_error" unless defined($db);

my $lh = SOMI::Log::History->new( { lvl => '*' } );

my $delta = 5 * 60;
my $a     = $lh->stat($delta);

$db->do('delete from statistics.logs');

my ( $min_t, $max_t );
foreach ( keys( %{$a} ) ) {
    if ( !defined($min_t) ) {
        $min_t = $_;
        $max_t = $_;
    }
    elsif ( $_ < $min_t ) {
        $min_t = $_;
    }
    elsif ( $_ > $max_t ) {
        $max_t = $_;
    }
}

if ( defined($min_t) && defined($max_t) ) {
    $db->begin_work;
    for ( my $ts = $min_t ; $ts <= $max_t ; $ts += $delta ) {
        if ( exists( $a->{$ts} ) ) {
            my $estat    = $a->{$ts};
            my $rec_time = POSIX::strftime( '%Y-%m-%d %T%z', localtime($ts) );
            my $len      = $delta;
            my ( $num_unknown, $num_error, $num_warn, $num_info, $num_notice, $num_debug ) = ( 0, 0, 0, 0, 0, 0 );

            $num_unknown = $estat->{SOMI::Log::History::LEVEL_UNKNOWN} if exists( $estat->{SOMI::Log::History::LEVEL_UNKNOWN} );
            $num_error   = $estat->{SOMI::Log::History::LEVEL_ERROR}   if exists( $estat->{SOMI::Log::History::LEVEL_ERROR} );
            $num_warn    = $estat->{SOMI::Log::History::LEVEL_WARNING} if exists( $estat->{SOMI::Log::History::LEVEL_WARNING} );
            $num_notice  = $estat->{SOMI::Log::History::LEVEL_NOTICE}  if exists( $estat->{SOMI::Log::History::LEVEL_NOTICE} );
            $num_info    = $estat->{SOMI::Log::History::LEVEL_INFO}    if exists( $estat->{SOMI::Log::History::LEVEL_INFO} );
            $num_debug   = $estat->{SOMI::Log::History::LEVEL_DEBUG}   if exists( $estat->{SOMI::Log::History::LEVEL_DEBUG} );

            $db->do(
'insert into statistics.logs (time, len, num_unknown, num_error, num_warn, num_info, num_notice, num_debug) values (?, ?, ?, ?, ?, ?, ?, ?)',
                {}, $rec_time, $len, $num_unknown, $num_error, $num_warn, $num_info, $num_notice, $num_debug
            );
        }
    }
    $db->commit;
}
