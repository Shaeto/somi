package SOMI::Workers::Alert::ClusterStatus;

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

my $notification_subject = q{ [ROUTERNAME] - Active node of the cluster has changed. Active node: [ACTIVE_NODE] };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide configuration session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    my $config = $man->config;
    if ( !defined($config) ) {
        $self->log->error('Failed to connect to configuration interface of the router');
        $self->status( 'FAILED', "error" );
        return;
    }

    my $cluster_info = `/usr/sbin/dcmsuexec job=get_cluster_status`;

    #--- for debug
    if ( -f SOMI::Const::VAR_PATH . '/work/cluster.txt' ) {
        $cluster_info = '';
        open( F, '<', SOMI::Const::VAR_PATH . '/work/cluster.txt' );
        while (<F>) {
            $cluster_info .= $_;
        }
        close(F);
    }

    $cluster_info =~ s/^(.*)<root>//s;

    $self->log->warn( 'ClusterStatus: cluster info:' . $cluster_info );

    my $cluster_status = 'OFF';
    if ( $cluster_info =~ /<cluster_status>(.*?)<\/cluster_status>/ ) {
        $cluster_status = $1;
    }
    else {
        $self->status( "Cluster OFF", "info" );
        return;
    }

    if ( $cluster_status eq 'OFF' ) {
        $self->status( "Cluster OFF", "info" );
        return;
    }

    $self->stash->{time_check} = time;
    my $active_node = '';
    if ( $cluster_info =~ /<active_node>(.*?)<\/active_node>/ ) {
        $active_node = $1;
    }
    my $active_node_host = '';
    if ( $active_node eq '1' ) {
        if ( $cluster_info =~ /<pri_addr>(.*?)<\/pri_addr>/ ) {
            $active_node_host = $1;
        }
    }
    if ( $active_node eq '2' ) {
        if ( $cluster_info =~ /<sec_addr>(.*?)<\/sec_addr>/ ) {
            $active_node_host = $1;
        }
    }

    my $last_active_node = $self->stash->{active_node} || '';

    my $send_email = 0;
    if ( $active_node_host ne $last_active_node ) {
        $self->stash->{active_node}             = $active_node_host;
        $self->stash->{active_node_change_time} = time;
        $send_email                             = 1;
    }

    my $active_node_change_time = $self->stash->{active_node_change_time} || '';
    $active_node_change_time = SOMI::Utils::DateTime::format_datetime($active_node_change_time);
    my $msg = "Last switchover " . $active_node_change_time . " to node " . $active_node_host;

    if ( $active_node_host eq '' ) {
        $msg = 'No active node.';
        $self->status( $msg, "warning" );
        $send_email = 2;
    }
    else {
        $self->status( $msg, "success" );
    }

    if ( $send_email != 0 ) {

        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        my $notification_interval = $self->params->{interval}->{value};
        $notification_interval = 600 unless defined $notification_interval && $notification_interval > 0;

        # check if allowed to send new email alert
        if ( abs( $current_time - $last_notify_time ) >= $notification_interval || $send_email == 1 ) {
            $self->stash->{last_notify_time} = time;

            my $device_serial   = $config->get_scalar('serialNumber') || 'unknown';
            my $device_hwid     = $config->get_scalar('hardwareId')   || 'unknown';
            my $device_hostname = SOMI::Model::Router::hostname;
            my $ip_address      = SOMI::Model::Router::get_ip_addresses;
            my $router_name     = SOMI::Model::Router::name;

            my $n_subject = $notification_subject;

            if ( $send_email == 2 ) {
                $n_subject = 'Warning! No active cluster node.';
            }

            $n_subject =~ s/\[ACTIVE_NODE\]/$active_node_host/mg;
            $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;

            my $n_body = $notification_body;

            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
            $n_body =~ s/\[MESSAGE\]/$msg/mg;
            $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;

            $self->notify( $n_subject, $n_body );
        }

    }
    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::ClusterStatus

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
