package SOMI::Metrics::System::DiskUtil;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Metrics::Metric';

use Time::HiRes qw( clock_gettime CLOCK_MONOTONIC );
use Cwd 'abs_path';
use POSIX;

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# in parameters:
#	$man - ref to instance of SOMI::Metrics
sub run {
    my $self = shift;
    my $man  = shift;

    if ( !open( MOUNTS, "/proc/mounts" ) ) {
        $self->log->error("Can't open /dev/mounts: $!");
        $self->status( 'FAILED', "error" );
        return;
    }

    # get list of mounted devices
    my $mounted_devices = {};
    while (<MOUNTS>) {
        my @m = split( /\s+/, $_ );
        if ( scalar(@m) ) {
            my $dev_path = abs_path( $m[0] );
            if ( $dev_path =~ /^\/dev\/(.+)$/ ) {
                my $dev_name = $1;
                my $dev_ss   = "/sys/block/$dev_name/queue/hw_sector_size";
                my $dev_stat = "/sys/class/block/$dev_name/stat";

                # get device statistics
                my $ds = {};
                if ( open( DEVSS, $dev_ss ) ) {
                    while (<DEVSS>) {
                        chomp;
                        $ds->{sector_size} = $_ + 0;
                        last;
                    }
                    close(DEVSS);
                }
                if ( open( DEVSTAT, $dev_stat ) ) {
                    while (<DEVSTAT>) {
                        chomp;
                        s/^\s+//g;
                        my @stat = split( /\s+/, $_ );
                        if ( scalar(@stat) >= 15 ) {
                            $ds->{read_ios}     = $stat[0];
                            $ds->{read_merges}  = $stat[1];
                            $ds->{read_sectors} = $stat[2];
                            $ds->{read_ticks}   = $stat[3];

                            $ds->{write_ios}     = $stat[4];
                            $ds->{write_merges}  = $stat[5];
                            $ds->{write_sectors} = $stat[6];
                            $ds->{write_ticks}   = $stat[7];

                            $ds->{discard_ios}     = $stat[11];
                            $ds->{discard_merges}  = $stat[12];
                            $ds->{discard_sectors} = $stat[13];
                            $ds->{discard_ticks}   = $stat[14];

                            $ds->{in_flight}     = $stat[8];
                            $ds->{io_ticks}      = $stat[9];
                            $ds->{time_in_queue} = $stat[10];
                        }
                        last;
                    }
                    close(DEVSTAT);
                }
                $mounted_devices->{$dev_name} = $ds;
            }
        }
    }
    close MOUNTS;

    my $disk_util = 0.0;

    my $last_calc_mtime   = $self->stash->{last_calc_mtime}   || 0;
    my $last_calc_ioticks = $self->stash->{last_calc_ioticks} || 0;

    my $current_mtime   = clock_gettime(CLOCK_MONOTONIC);
    my $current_ioticks = 0.0;
    foreach my $dev ( keys %{$mounted_devices} ) {
        $current_ioticks += ( $mounted_devices->{$dev}->{io_ticks} || 0 );
    }

    if ( $current_ioticks >= $last_calc_ioticks && $current_mtime > $last_calc_mtime ) {
        $disk_util = 100.0 * ( $current_ioticks - $last_calc_ioticks ) / ( 1000 * ( $current_mtime - $last_calc_mtime ) );
    }
    $self->stash->{last_calc_mtime}   = $current_mtime;
    $self->stash->{last_calc_ioticks} = $current_ioticks;

    $self->metric($disk_util);

    return;
}

1;
__END__

=head1 NAME
SOMI::Metrics::System::DiskUtil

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
