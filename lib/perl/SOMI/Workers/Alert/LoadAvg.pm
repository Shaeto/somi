package SOMI::Workers::Alert::LoadAvg;

use strict;
use warnings;

use POSIX;

# base class for all alerts
use parent 'SOMI::Workers::Alert';
use SOMI::Model::Router;

my $notification_body = q{
<b>NS SOMI</b><br> <br>
<b>Unifier name</b>: [ROUTERNAME]<br>
<b>Host name</b>: [HOSTNAME]<br>
<b>Serial number</b>: [SERIAL]<br>
<b>Hardware ID</b>: [HARDWAREID]<br>
<br>
<b><font color=red>[UTILIZATION]</font></b><br>
<br>
<br>This e-mail was generated automatically, please <b>do not reply</b>.<br>
<br>Please contact support@novoscript.ru if you have questions.<br>
};

my $notification_subject = q{ [ROUTERNAME] - System Load Average on [IPADDR] was exceeded with [OVERLOAD]! };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide config session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    if ( !open( CPU, "/proc/cpuinfo" ) ) {
        $self->log->error("Can't open cpuinfo: $!");
        $self->status( 'FAILED', "error" );
        return;
    }
    my $num_cpu_online = scalar( map /^processor/, <CPU> );
    close CPU;

    if ( $num_cpu_online <= 0 ) {
        $self->log->error("cpuinfo reported wrong number of online cpu $num_cpu_online!");
        $self->status( 'FAILED', "error" );
        return;
    }

    if ( !open( LOADAVG, "/proc/loadavg" ) ) {
        $self->log->error("Can't open loadavg: $!");
        $self->status( 'FAILED', "error" );
        return;
    }
    my @loadavg = split( /\s+/, <LOADAVG> );
    close LOADAVG;

    if ( scalar(@loadavg) != 5 ) {
        $self->log->error( "incompatible loadavg file format (" . scalar(@loadavg) . ")!" );
        $self->status( 'FAILED', "error" );
        return;
    }

    my $alert_load = $self->params->{value}->{value};

    $alert_load = 0.9 unless defined $alert_load && $alert_load > 0;

    my $last_15m_load = $loadavg[2];

    my $real_load = $last_15m_load - $num_cpu_online;

    if ( $real_load > 0 ) {
        my $overload = int( ( $real_load / $num_cpu_online ) * 100.0 );

        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        my $notification_interval = $self->params->{interval}->{value};
        $notification_interval = 3600 unless defined $notification_interval && $notification_interval > 0;

        my $utilization = "During the last 15 minutes, the system was overloaded with $overload% on average";

        if ( abs( $current_time - $last_notify_time ) >= $notification_interval ) {
            my $config      = $man->config;
            my $n_subject = $notification_subject;

            my $device_serial   = defined($config) ? ( $config->get_scalar('serialNumber') // 'unknown' ) : 'unknown';
            my $device_hwid     = defined($config) ? ( $config->get_scalar('hardwareId')   // 'unknown' ) : 'unknown';
            my $device_hostname = SOMI::Model::Router::hostname;
            my $ip_address      = SOMI::Model::Router::get_ip_addresses;
            my $router_name     = SOMI::Model::Router::name;

            $n_subject =~ s/\[IPADDR\]/$ip_address/mg;
            $n_subject =~ s/\[OVERLOAD\]/$overload%/mg;
            $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;

            my $n_body = $notification_body;

            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
            $n_body =~ s/\[UTILIZATION\]/$utilization/mg;
            $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;

            $self->notify( $n_subject, $n_body );

            # store notification time to the alert persistent store
            $self->stash->{last_notify_time} = $current_time;
        }

        $self->status( "$overload% overload", "warning" );
    }
    else {
        my $idling = int( ( -$real_load / $num_cpu_online ) * 100.0 );
        $self->status( ( 100 - $idling ) . "% load", "success" );
    }
    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::LoadAvg

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
