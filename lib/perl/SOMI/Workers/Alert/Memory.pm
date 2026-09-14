package SOMI::Workers::Alert::Memory;

use strict;
use warnings;

use SOMI::Utils::DateTime;
use SOMI::Model::Router;

# base class for all alerts
use parent 'SOMI::Workers::Alert';

my $notification_body = q{
<b>NS SOMI</b><br> <br>
<b>Unifier name</b>: [ROUTERNAME]<br>
<b>Host name</b>: [HOSTNAME]<br>
<b>Serial number</b>: [SERIAL]<br>
<b>Hardware ID</b>: [HARDWAREID]<br>
<br>
<b><font color=red>[MESSAGE]</font></b><br>
<br>
<br>This e-mail was generated automatically, please <b>do not reply</b>.<br>
<br>Please contact support@novoscript.ru if you have questions.<br>
};

my $notification_subject = q{ [ROUTERNAME] - Memory usage on [IPADDR] is [MEMUSED]};

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide config session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    if ( !open( MEM, "/proc/meminfo" ) ) {
        $self->log->error("Can't open meminfo: $!");
        $self->status( 'FAILED', "error" );
        return;
    }

    my $MemTotal     = -1;
    my $MemAvailable = -1;

    while ( my $line = <MEM> ) {
        if ( index( $line, "MemTotal:" ) == 0 ) {
            if ( $line =~ /^MemTotal:\s+(\d+)\s+kB\s+$/ ) {
                $MemTotal = $1 + 0;
            }
        }
        elsif ( index( $line, "MemAvailable:" ) == 0 ) {
            if ( $line =~ /^MemAvailable:\s+(\d+)\s+kB\s+$/ ) {
                $MemAvailable = $1 + 0;
            }
        }
    }
    close MEM;

    if ( $MemTotal < 0 || $MemAvailable < 0 ) {
        $self->log->error("meminfo reported wrong MemTotal/MemAvailable sizes!");
        $self->status( 'FAILED', "error" );
        return;
    }

    my $maxsize   = $self->params->{value}->{value};
    my $r_maxsize = 100 - int( 100 * $MemAvailable / $MemTotal );

    if ( $r_maxsize > $maxsize ) {
        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        my $notification_interval = $self->params->{interval}->{value};
        $notification_interval = 3600 unless defined $notification_interval && $notification_interval > 0;

        my $message = "$r_maxsize% of memory is used";

        if ( abs( $current_time - $last_notify_time ) >= $notification_interval ) {
            my $config      = $man->config;
            my $n_subject = $notification_subject;

            my $device_serial   = defined($config) ? ( $config->get_scalar('serialNumber') // 'unknown' ) : 'unknown';
            my $device_hwid     = defined($config) ? ( $config->get_scalar('hardwareId')   // 'unknown' ) : 'unknown';
            my $device_hostname = SOMI::Model::Router::hostname;
            my $ip_address      = SOMI::Model::Router::get_ip_addresses;
            my $router_name     = SOMI::Model::Router::name;

            $n_subject =~ s/\[IPADDR\]/$ip_address/mg;
            $n_subject =~ s/\[MEMUSED\]/$r_maxsize%/mg;
            $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;

            my $n_body = $notification_body;

            $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;
            $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[MESSAGE\]/$message/mg;

            $self->notify( $n_subject, $n_body );

            # store notification time to the alert persistent store
            $self->stash->{last_notify_time} = $current_time;
        }

        $self->status( "$r_maxsize% used", "warning" );
    }
    else {
        $self->status( "$r_maxsize% used", "success" );
    }

    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::Memory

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
