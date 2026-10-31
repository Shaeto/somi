package SOMI::Workers::Alert::RoutingAttempts;

use strict;
use warnings;

use v5.26;

use IO::File;

use Mojolicious::Renderer;

use Mojo::Template;

use SOMI::Lib;
use SOMI::Model::Router;

use parent 'SOMI::Workers::Alert';

sub new { shift->SUPER::new(@_) }

sub build_notification {
    my ( $config, $destinations, $attempts ) = @_;

    my $info = get_router_info($config);

    my $renderer = Mojolicious::Renderer->new;
    push( @{ $renderer->classes }, 'SOMI::Workers::Alert::RoutingAttempts' );

    my $template = $renderer->get_data_template(
        {
            template => 'body',
            format   => 'html',
            handler  => 'ep'
        }
    );

    # chomp() needed as a workaround for:
    # https://github.com/kraih/mojo/issues/1041
    chomp(
        my $body = Mojo::Template->new( vars => 1 )->render(
            $template,
            {
                destinations => $destinations,
                attempts     => $attempts,
                serial       => $info->{serial},
                name         => $info->{name},
                hwid         => $info->{hwid},
                hostname     => $info->{hostname},
                ip_address   => $info->{ip_address}
            }
        )
    );

    return { body => $body };
}

sub get_router_info {
    my $config = shift;
    my $info = {};

    my $fh = IO::File->new( SOMI::Const::VAR_LIB_PATH . '/registration', 'r' );

    if ( defined($fh) ) {
        my @lines = $fh->getlines;
        chomp( $info->{name}  = ( split( /=/, ( grep { /name/ } @lines )[0] ) )[1]  || 'Not available' );
        chomp( $info->{addr}  = ( split( /=/, ( grep { /addr/ } @lines )[0] ) )[1]  || 'Not available' );
        chomp( $info->{email} = ( split( /=/, ( grep { /email/ } @lines )[0] ) )[1] || 'Not available' );
        chomp( $info->{phone} = ( split( /=/, ( grep { /phone/ } @lines )[0] ) )[1] || 'Not available' );
        $fh->close;
    }
    else {
        $info->{name}  = 'Not available';
        $info->{addr}  = 'Not available';
        $info->{email} = 'Not available';
        $info->{phone} = 'Not available';
    }

    if ( defined($config) ) {
        $info->{serial} = $config->get_scalar('serialNumber') || 'Not available';
        $info->{hwid}   = $config->get_scalar('hardwareId')   || 'Not available';
    }
    else {
        $fh = IO::File->new( SOMI::Const::VAR_LIB_PATH . '/serial', 'r' );
        if ( defined($fh) ) {
            chomp( $info->{serial} = $fh->getline || 'Not available' );
            undef($fh);
        }
        $info->{hwid} = 'Not available';
    }

    $info->{hostname}   = SOMI::Model::Router::hostname;
    $info->{ip_address} = SOMI::Model::Router::get_ip_addresses;

    return $info;
}

sub run {
    my $self         = shift;
    my $man          = shift;
    my $destinations = {};
    my $attempts     = {};

    my $config = $man->config;
    if ( !defined($config) ) {
        $self->log->error('Failed to connect to the configuration! Won\'t be able to check the routing queue!');
        $self->status( 'Error', 'error' );
    }

    my ($route_queue_table, $cond) = $config->get_table('routeQueueTable');

    foreach my $entry (@{$route_queue_table}) {
        my ( $key, $item ) = ($entry->{ id }, $entry->{ value });

        if ( $item->{rqAttempts} > $self->params->{value}->{value} ) {
            my $destination = $item->{rqDestination};

            # RUI-2659: On v.5.X, the destination is an URL that points to the related Remote AE Title configuration:
            # 'config:///aeRemoteTable/3'
            if ( $destination =~ /config:\/\/\/aeRemoteTable\/(\d+)/ ) {
                my $ae_id           = $1;
                my $ae_remote_table = $config->get_record('aeRemoteTable', $ae_id);

                $destination = $ae_remote_table->{value}->{'address'} if defined($destination);
            }

            my ($accession) = $item->{rqStudyDetails} =~ /Acc: (\w+)$/;
            $accession = "N/A" unless ( defined($accession) );

            my $num_attempts = $item->{rqAttempts};

            my $threshold = $self->params->{value}->{value};
            $self->log->warn(
"AccessionNumber: $accession could not be delivered to destination: $destination in $num_attempts attempts, which exceeds the threshold: $threshold"
            );
            $destinations->{$accession} = $destination;
            $attempts->{$accession}     = $num_attempts;
        }
    }

    if ( keys %{$destinations} ) {

        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        my $notification_interval = $self->params->{interval}->{value};
        $notification_interval = 600 unless defined $notification_interval && $notification_interval > 0;

        my $num_of_items_reported = keys %{$destinations};

        if ( abs( $current_time - $last_notify_time ) >= $notification_interval ) {

            my $notification = build_notification( $config, $destinations, $attempts );
            my $info         = get_router_info($config);

            my $subject = "$info->{name} - Number of routing attempts exceeded for $num_of_items_reported studies";
            $self->log->warn("Sending a notification on too many delivery attempts.");
            $self->notify( $subject, $notification->{body} );

            $self->stash->{last_notify_time} = $current_time;
        }

        $self->status( "$num_of_items_reported studies", 'warning' );
    }
    else {
        $self->status( 'OK', 'success' );
    }
}

1;

__DATA__
@@ body.html.ep
<!DOCTYPE html>
<html>
<head>
  <style>
    table, th, td {
      width: "100%";
      border: 1px solid black;
      border-collapse: collapse;
      transform: translateX(30px);
    }
      th, td {
      padding: 15px;
    }
  </style>
<body>
	<br><br>
  <b>Unifier name:</b> <%= $name %>
  <br>
  <b>Serial number:</b> <%= $serial %>, <b>Hardware ID:</b> <%= $hwid %>
  <br>
  <b>Hostname:</b> <%= $hostname %>, <b>IP address:</b> <%= $ip_address %>
  <br><br>
  <b>Destinations that exceeded the number of routing attempts threshold:</b>
  <br><br>
  <blockquote>
  <table>
    <tr>
      <th>Destination</th>
      <th>Attempts</th>
    </tr>
    <% for my $accession (keys %{ $destinations }) { %>
    <tr>
      <td><%= $destinations->{$accession} %></td>
      <td><%= $attempts->{$accession} %></td>
    </tr>
    <% } %>
  </table>
  </blockquote>
  <br>This e-mail was generated automatically, please <b>do not reply</b>.<br>
  <br>Please contact support@novoscript.ru if you have questions.<br>
</body>
</html>
__END__

=head1 NAME
SOMI::Workers::Alert::RoutingAttempts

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
