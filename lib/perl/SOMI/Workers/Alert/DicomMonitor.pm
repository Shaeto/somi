package SOMI::Workers::Alert::DicomMonitor;

use strict;
use warnings;

use SOMI::Utils::DateTime;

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

my $notification_subject =
  q{ [ROUTERNAME] - DICOM device is not responding: [REMOTEDEV], last checked: [LASTCHECK], checked from: [IPADDR] };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide configuration session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    my $broken_remotes = {};

    my $config = $man->config;

    # well, we can continue without storages but can't w/o configuration
    if ( !defined($config)) {
        $self->log->error('Failed to connect to configuration interface of the router');
        $self->status( 'FAILED', "error" );
        return;
    }

    # get maximum number of failed tries before we send alert
    my $max_tries = $self->params->{value}->{value};

    my ($remotes, $cond) = $config->get_table('aeRemoteTable');
    if (defined($remotes)) {
        my $num_of_died = 0;
        my $num_remotes = 0;

        my $message = '';

        foreach my $entry (@{$remotes}) {
            my ( $index, $remote ) = ($entry->{ id }, $entry->{ value });

            if ( $remote->{'check-connection'} > 0 ) {
                my $last_check_date = $remote->{'last-check-connection-date'};
                if ($last_check_date) {
                    my $uid = $remote->{'uid'};

                    $self->stash->{monitoring}         = {} unless exists $self->stash->{monitoring};
                    $self->stash->{monitoring}->{$uid} = {} unless exists $self->stash->{monitoring}->{$uid};

                    if ( !exists( $self->stash->{monitoring}->{$uid}->{last_check_date} )
                        || $last_check_date != $self->stash->{monitoring}->{$uid}->{last_check_date} )
                    {
                        if ( $remote->{'last-check-connection-status'} != 1 ) {
                            my $remote_details = $remote->{'address'};
                            my $last_checked = SOMI::Utils::DateTime::format_datetime($last_check_date);

                            $broken_remotes->{$remote_details} = $last_checked;
                            $message .= $remote_details . ' is down, last checked on: ' . $last_checked . '<br>';
                            $num_of_died++;
                        }
                        $self->stash->{monitoring}->{$uid}->{last_check_date} = $last_check_date;
                    }
                }
                $num_remotes++;
            }
        }

        if ($num_of_died) {
            my $current_time = time;

            my $last_notify_time = $self->stash->{last_notify_time} || 0;

            my $notification_interval = $self->params->{interval}->{value};
            $notification_interval = 300 unless defined $notification_interval && $notification_interval > 0;

            if ( abs( $current_time - $last_notify_time ) >= $notification_interval ) {

                my $device_serial   = $config->get_scalar('serialNumber') // 'unknown';
                my $device_hwid     = $config->get_scalar('hardwareId')   // 'unknown';
                my $device_hostname = SOMI::Model::Router::hostname;
                my $ip_address      = SOMI::Model::Router::get_ip_addresses;
                my $router_name     = SOMI::Model::Router::name;

                # Notify on each dead remote device separately, but include all the dead device AEs in the message body.
                for my $broken_remote ( keys %{$broken_remotes} ) {
                    my $n_subject = $notification_subject;

                    $n_subject =~ s/\[REMOTEDEV\]/$broken_remote/mg;
                    $n_subject =~ s/\[LASTCHECK\]/$broken_remotes->{$broken_remote}/mg;
                    $n_subject =~ s/\[IPADDR\]/$ip_address/mg;
                    $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;

                    my $n_body = $notification_body;

                    $n_body =~ s/\[SERIAL\]/$device_serial/mg;
                    $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
                    $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
                    $n_body =~ s/\[MESSAGE\]/$message/mg;
                    $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;

                    $self->notify( $n_subject, $n_body );
                }

                # store notification time to the alert persistent store
                $self->stash->{last_notify_time} = $current_time;
            }

            $self->status( "$num_of_died DOWN", "warning" );
        }
        else {
            if ($num_remotes) {
                $self->status( "OK [$num_remotes]", "success" );
            }
            else {
                $self->status( "disabled", "warning" );
            }
        }
    }
    else {
        $self->log->error( 'Failed to get list of remote dicom devices ' . $config->last_error );
        $self->status( 'FAILED', "error" );
    }
    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::DicomMonitor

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
