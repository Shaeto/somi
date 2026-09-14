package SOMI::Workers::Alert::DicomQueueSize;

use strict;
use warnings;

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
<b><font color=red>[MESSAGE]</font></b><br>
<br>
<br>This e-mail was generated automatically, please <b>do not reply</b>.<br>
<br>Please contact support@novoscript.ru if you have questions.<br>
};

my $notification_subject = q{ [ROUTERNAME] - [NUM_EXAMS] exams currently queued to all destinations on [IPADDR]! };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide config session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    my $config = $man->config;

    # well, we can continue without storages but can't w/o config
    if ( !defined($config) ) {
        $self->log->error('Failed to connect to config interface of the router');
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    # get number of exams in outgoing queue you want to alert on
    my $max_exams = $self->params->{value}->{value};

    # get size of outgoing dicom queue
    my $queue_size = $config->get_scalar('routeQueueSize');

    if ( !defined $queue_size ) {
        $self->log->error('Failed to read routeQueueSize');
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    if ( $queue_size > $max_exams ) {
        $self->log->info("Outgoing dicom queue currently contains $queue_size exams, this is more than $max_exams");

        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        my $notification_interval = $self->params->{interval}->{value};
        $notification_interval = 600 unless defined $notification_interval && $notification_interval > 0;

        # check if allowed to send new email alert
        if ( abs( $current_time - $last_notify_time ) >= $notification_interval ) {
            my $device_serial   = $config->get_scalar('serialNumber') // 'unknown';
            my $device_hwid     = $config->get_scalar('hardwareId')   // 'unknown';
            my $device_hostname = SOMI::Model::Router::hostname;
            my $ip_address      = SOMI::Model::Router::get_ip_addresses;
            my $router_name     = SOMI::Model::Router::name;

            my $n_subject = $notification_subject;

            $n_subject =~ s/\[NUM_EXAMS\]/$queue_size/mg;
            $n_subject =~ s/\[IPADDR\]/$ip_address/mg;
            $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;

            my $n_body = $notification_body;

            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
            $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;

            my $message = "$queue_size studies are currently in the routing queue";

            $n_body =~ s/\[MESSAGE\]/$message/mg;

            $self->notify( $n_subject, $n_body );

            # store notification time to the alert persistent store
            $self->stash->{last_notify_time} = $current_time;
        }

        # set alert current status
        $self->status( "$queue_size", "warning" );
    }
    else {
        # set alert current status
        $self->status( "$queue_size", "success" );
    }

    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::DicomQueueSize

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
