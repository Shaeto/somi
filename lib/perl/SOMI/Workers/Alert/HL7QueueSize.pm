package SOMI::Workers::Alert::HL7QueueSize;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Workers::Alert';

use SOMI::Const;
use SOMI::Model::Router;
use File::Find;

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

my $notification_subject = q{ [ROUTERNAME] - HL7 queue backlog: [NUM_EXAMS] messages currently in queue on [IPADDR]! };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide config session and storages
sub run {
    my $self = shift;
    my $man  = shift;

    $self->log->info("Outgoing HL7 queue currently");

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
    my $sizeQueueByStorage = {};

    #    my $obj = SOMI::HL7::HL7DBRoute->new();
    #    my $queue_size = $obj->getQueueSize($sizeQueueByStorage);

    my $queue_size = $self->getQueueSize( $man->storages, $sizeQueueByStorage );

    if ( $queue_size > $max_exams ) {
        $self->log->info("Outgoing HL7 queue currently contains $queue_size messages, this is more than $max_exams");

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

            my $message = "$queue_size messages currently in the HL7 outgoing queue";

            # Apparently this is not implemented yet or needs to be fixed.

            #	    $message.='<br>Messages by storage:<br>';
            #            foreach my $storage (sort keys (%{$sizeQueueByStorage})) {
            #                $message.=$storage.': '.$sizeQueueByStorage->{$storage}."<br>";
            #            }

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

sub getQueueSize {
    my $self          = shift;
    my $Storages      = shift;
    my $sizeByStorage = shift || {};

    return 0 unless defined($Storages);

    my @find_dirs;
    for ( my $i = 0 ; $i < $Storages->num ; $i++ ) {
        my $s = $Storages->storage($i);
        $sizeByStorage->{ $s->name } = 0;
        push @find_dirs, SOMI::Const::STORAGES_PATH . '/' . $s->name . '/hl7route';
        push @find_dirs, SOMI::Const::STORAGES_PATH . '/' . $s->name . '/hl7queue';
    }

    my $size = 0;

    find sub {
        my $file_name = $File::Find::name;

        if ( $file_name =~ /^(.*)\.out$/ && $file_name !~ /\/bad\// ) {

            if ( -f "$file_name" ) {
                $size++;
                my $stpath = SOMI::Const::STORAGES_PATH;
                if ( $file_name =~ /^$stpath\/(.*?)\// ) {
                    my $st_name = $1;
                    if ( exists( $sizeByStorage->{$st_name} ) ) {
                        $sizeByStorage->{$st_name}++;
                    }
                    else {
                        $sizeByStorage->{$st_name} = 0;
                    }
                }

            }
        }
    }, (@find_dirs);

    return $size;
}

sub getQueueSizeBase {
    my $self          = shift;
    my $sizeByStorage = shift || {};

    my $cmd =
qq(select storage.name, count(*) from hl7route, storage where (fk_storage=storage.recid) AND (hl7route.status in ('awaiting','queue')) group by storage.name);
    my $sth = $self->{dbh}->prepare($cmd);
    $sth->execute();

    my $size = 0;
    while ( my ( $storiage, $st_size ) = $sth->fetchrow() ) {
        $st_size = 0 unless $st_size;
        $sizeByStorage->{$storiage} = $st_size;
        $size += $st_size;
    }

    return $size;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::HL7QueueSize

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
