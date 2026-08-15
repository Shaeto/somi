package SOMI::Utils::Cronvalidate;

use strict;
use warnings;
use DateTime;

#
# use SOMI::Utils::Cronvalidate;
# my $t = SOMI::Utils::Cronvalidate->new('*/5 7-18 * * *');
# if ( $t->validate_time ) {}
#

sub new {
    my $class = shift;
    my $cron  = shift;
    my $can   = { cron => $cron };
    my $obj   = bless $can, $class;

    $obj->_init;

    return $obj;
}

sub new_cron {
    my $obj = shift;
    $obj->{cron} = shift;

    $obj->_init;
}

sub validate_time {
    my $obj = shift;

    my ( $sec, $min, $hour, $mday, $mon, $year, $wday, $yday, $isdst ) = localtime(time);

    $mon++;
    $year += 1900;
    $mday--;

    #	print qq($min,$hour,$mday,$mon,$year,$wday   $sec)."\n";

    my $ret = 1;

    unless ( $obj->{min_data}->{$min} ) {
        $ret = 0;
    }

    unless ( $obj->{hour_data}->{$hour} ) {
        $ret = 0;
    }

    unless ( $obj->{dom_data}->{$mday} ) {
        $ret = 0;
    }

    unless ( $obj->{month_data}->{$mon} ) {
        $ret = 0;
    }

    unless ( $obj->{dow_data}->{$wday} ) {
        $ret = 0;
    }

    return $ret;
}

sub _init {
    my $obj = shift;

    ( $obj->{min}, $obj->{hour}, $obj->{dom}, $obj->{month}, $obj->{dow} ) = split( / /, $obj->{cron} );

    $obj->_set_minute;
    $obj->_set_hour;
    $obj->_set_day_of_month;
    $obj->_set_month;
    $obj->_set_day_of_week;
}

sub _set_minute {
    my $obj = shift;

    foreach my $min ( 0 .. 60 ) {
        $obj->{min_data}->{$min} = 0;
    }

    foreach my $entry ( split( /,/, $obj->{min} ) ) {
        my ( $num,  $interval ) = split( /\//, $entry );
        my ( $num1, $num2 )     = split( /\-/, $num );

        if ( $interval && $num2 ) {
            for ( my $i = $num1 ; $i <= $num2 ; $i = $i + $interval ) {
                $obj->{min_data}->{$i} = 1;
            }
        }
        elsif ($interval) {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 60 ; $i = $i + $interval ) {
                    $obj->{min_data}->{$i} = 1;
                }
            }
        }
        elsif ($num2) {
            for ( my $i = $num1 ; $i <= $num2 ; $i++ ) {
                $obj->{min_data}->{$i} = 1;
            }
        }
        else {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 60 ; $i++ ) {
                    $obj->{min_data}->{$i} = 1;
                }
            }
            else {
                $obj->{min_data}->{$num1} = 1;
            }
        }
    }
}

sub _set_hour {
    my $obj = shift;

    foreach my $hour ( 0 .. 24 ) {
        $obj->{hour_data}->{$hour} = 0;
    }

    foreach my $entry ( split( /\,/, $obj->{hour} ) ) {
        my ( $num,  $interval ) = split( /\//, $entry );
        my ( $num1, $num2 )     = split( /\-/, $num );

        if ( $interval && $num2 ) {
            for ( my $i = $num1 ; $i <= $num2 ; $i = $i + $interval ) {
                $obj->{hour_data}->{$i} = 1;
            }
        }
        elsif ($interval) {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 24 ; $i = $i + $interval ) {
                    $obj->{hour_data}->{$i} = 1;
                }
            }
        }
        elsif ($num2) {
            for ( my $i = $num1 ; $i <= $num2 ; $i++ ) {
                $obj->{hour_data}->{$i} = 1;
            }
        }
        else {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 24 ; $i++ ) {
                    $obj->{hour_data}->{$i} = 1;
                }
            }
            else {
                $obj->{hour_data}->{$num1} = 1;
            }
        }
    }
}

sub _set_day_of_month {
    my $obj = shift;

    foreach my $dom ( 0 .. 31 ) {
        $obj->{dom_data}->{$dom} = 0;
    }

    foreach my $entry ( split( /\,/, $obj->{dom} ) ) {
        my ( $num,  $interval ) = split( /\//, $entry );
        my ( $num1, $num2 )     = split( /-/,  $num );

        if ( $interval && $num2 ) {
            for ( my $i = $num1 ; $i <= $num2 ; $i = $i + $interval ) {
                $obj->{dom_data}->{$i} = 1;
            }
        }
        elsif ($interval) {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 31 ; $i = $i + $interval ) {
                    $obj->{dom_data}->{$i} = 1;
                }
            }
        }
        elsif ($num2) {
            for ( my $i = $num1 ; $i <= $num2 ; $i++ ) {
                $obj->{dom_data}->{$i} = 1;
            }
        }
        else {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 31 ; $i++ ) {
                    $obj->{dom_data}->{$i} = 1;
                }
            }
            else {
                $obj->{dom_data}->{$num1} = 1;
            }
        }
    }
}

sub _set_month {
    my $obj = shift;

    foreach my $month ( 0 .. 12 ) {
        $obj->{month_data}->{$month} = 0;
    }

    foreach my $entry ( split( /\,/, $obj->{month} ) ) {
        my ( $num,  $interval ) = split( /\//, $entry );
        my ( $num1, $num2 )     = split( /-/,  $num );

        if ( $interval && $num2 ) {
            for ( my $i = $num1 ; $i <= $num2 ; $i = $i + $interval ) {
                $obj->{month_data}->{$i} = 1;
            }
        }
        elsif ($interval) {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 12 ; $i = $i + $interval ) {
                    $obj->{month_data}->{$i} = 1;
                }
            }
        }
        elsif ($num2) {
            for ( my $i = $num1 ; $i <= $num2 ; $i++ ) {
                $obj->{month_data}->{$i} = 1;
            }
        }
        else {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 12 ; $i++ ) {
                    $obj->{month_data}->{$i} = 1;
                }
            }
            else {
                $obj->{month_data}->{$num1} = 1;
            }
        }
    }
}

sub _set_day_of_week {
    my $obj = shift;

    foreach my $dow ( 0 .. 7 ) {
        $obj->{dow_data}->{$dow} = 0;
    }

    foreach my $entry ( split( /\,/, $obj->{dow} ) ) {
        my ( $num,  $interval ) = split( /\//, $entry );
        my ( $num1, $num2 )     = split( /-/,  $num );

        if ( $interval && $num2 ) {
            for ( my $i = $num1 ; $i <= $num2 ; $i = $i + $interval ) {
                $obj->{dow_data}->{$i} = 1;
            }
        }
        elsif ($interval) {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 7 ; $i = $i + $interval ) {
                    $obj->{dow_data}->{$i} = 1;
                }
            }
        }
        elsif ($num2) {
            for ( my $i = $num1 ; $i <= $num2 ; $i++ ) {
                $obj->{dow_data}->{$i} = 1;
            }
        }
        else {
            if ( $num1 eq '*' ) {
                for ( my $i = 0 ; $i <= 7 ; $i++ ) {
                    $obj->{dow_data}->{$i} = 1;
                }
            }
            else {
                $obj->{dow_data}->{$num1} = 1;
            }
        }
    }
}

1;
__END__
