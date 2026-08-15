package SOMI::Workers::Alert::DicomQueueDestStatus;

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

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide configuration session and storages
sub run {
    my $self   = shift;
    my $man    = shift;
    my $params = shift;

    if ( ref($params) eq 'HASH' && exists( $params->{events} ) && ref( $params->{events} ) eq 'ARRAY' ) {
        my $events = $params->{events};

        if ( scalar( @{$events} ) ) {
            my $config = $man->config;

            my ( $device_serial, $device_hwid ) = ( SOMI::Model::Router::serial, 'unknown' );

            if ( defined($config) ) {
                $device_hwid = $config->get_scalar('hardwareId') // 'unknown';
            }

            my $device_hostname = SOMI::Model::Router::hostname;
            my $ip_address      = SOMI::Model::Router::get_ip_addresses;
            my $router_name     = SOMI::Model::Router::name;

            my $n_body = $notification_body;

            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[HOSTNAME\]/$device_hostname/mg;
            $n_body =~ s/\[ROUTERNAME\]/$router_name/mg;

            foreach my $e ( @{$events} ) {

                if ( $e->name eq 'DICOM-DESTINATION-DOWN' ) {
                    my $uid  = $e->other('uid');
                    my $ae   = $e->other('ae');
                    my $host = $e->other('host');
                    my $port = $e->other('port');

                    my $message   = "dicom destination ($ae:$host:$port) is DOWN on $ip_address";
                    my $n_subject = "[ROUTERNAME] - " . $message;
                    my $m_body    = $n_body;

                    $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;
                    $m_body    =~ s/\[MESSAGE\]/$message/mg;

                    $self->notify( $n_subject, $m_body );
                }
                elsif ( $e->name eq 'DICOM-DESTINATION-UP' ) {
                    my $uid  = $e->other('uid');
                    my $ae   = $e->other('ae');
                    my $host = $e->other('host');
                    my $port = $e->other('port');

                    # generate audit email
                    my $email = SOMI::Model::Router::email();

                    my $message   = "dicom destination ($ae:$host:$port) is UP on $ip_address";
                    my $n_subject = "[ROUTERNAME] - " . $message;
                    my $m_body    = $n_body;

                    $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;
                    $m_body    =~ s/\[MESSAGE\]/$message/mg;

                    $self->notify( $n_subject, $m_body );
                }
                elsif ( $e->name eq 'DICOM-ROUTE-SWITCH-CHANNEL' ) {
                    my $prev_ae   = $e->other('prev_ae');
                    my $prev_host = $e->other('prev_host');
                    my $prev_port = $e->other('prev_port');
                    my $new_ae    = $e->other('new_ae');
                    my $new_host  = $e->other('new_host');
                    my $new_port  = $e->other('new_port');

                    my $route_uid = $e->other('route_uid');

                    # 0 - main, 1 - backup channel (failover)
                    my $new_channel       = $e->other('channel');
                    my $prev_channel_name = $new_channel eq '0' ? 'backup' : 'main';
                    my $new_channel_name  = $new_channel eq '0' ? 'main'   : 'backup';

                    my $message =
"dicom router switched transport channel from $prev_channel_name ($prev_ae:$prev_host:$prev_port) to $new_channel_name ($new_ae:$new_host:$new_port) on $ip_address";
                    my $n_subject = "[ROUTERNAME] - " . $message;
                    my $m_body    = $n_body;

                    $n_subject =~ s/\[ROUTERNAME\]/$router_name/mg;
                    $m_body    =~ s/\[MESSAGE\]/$message/mg;

                    $self->notify( $n_subject, $m_body );

                }

            }

        }
    }

    # set alert current status
    $self->status( "watching", "success" );

    return;
}

1;
__END__

=head1 NAME
SOMI::Workers::Alert::DicomQueueDestStatus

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
