package SOMI::Metrics::Report::SupportPrometheus;

use strict;
use warnings;

use parent 'SOMI::Metrics::Report';

use SOMI::Model::Router;
use Mojo::UserAgent;

# inherit class constructor
sub new { shift->SUPER::new(@_) }

sub run {
    my $self    = shift;
    my $metrics = shift;

    my $servers_path   = '/var/lib/somi/support/servers.list';
    my $options_path   = '/var/lib/somi/support/support';
    my $telemetry_file = '/var/lib/somi/auto.report_state';

    unless ( -e $telemetry_file ) {
        $self->log->warn("The service is disabled. Check the Send Telemetry option from the Help -> Support page.");
        return $self;
    }

    open my $servers_file, '<', $servers_path;
    chomp( my @servers = <$servers_file> );
    close $servers_file;

    open my $options_file, '<', $options_path;
    chomp( my @options = <$options_file> );
    close $options_file;

    my $port = 22;
    for my $line (@options) {
        $port = $1 if $line =~ /out_port=(\d+)/;
    }

    my $user = 'somi';

    my $url = $self->config->{url}->{value};

    if ($url) {
        my $data;

        foreach my $m ( values( %{$metrics} ) ) {
            $data .= "# TYPE $m->{ name } $m->{ type }\n";
            $data .= "$m->{ name } $m->{ value }\n";
        }

        my $serial = SOMI::Model::Router->serial;
        $url =~ s/\/+$//g;
        $url .= '/' . $serial;

        $data .= "url:$url";

        my $host;

        for my $host (@servers) {
            if ($host) {
                open SSH,
"| /usr/bin/ssh -q -p $port -2 -o ConnectTimeout=30 -o ChallengeResponseAuthentication=no -o PasswordAuthentication=no -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o BatchMode=yes -i /usr/share/somi/support/client somi\@$host -s router_metrics"
                  or $self->log->error("Could not open SSH connection. $!");
                print SSH $data . "\n";
                close SSH;

                $self->log->error("Failed to push metrics to $host:$port!") if ( $? != 0 );
            }
        }

        # my $ua = Mojo::UserAgent->new;
        # my $tx = $ua->insecure(1)->post( $url, { 'Content-Type' => 'text/plain' }, $data );

       # if ( !$tx->res->is_success ) {
       #     $self->log->error( "Failed to push metrics to $url: " . ($tx->res->body || '') . ' [' . ($tx->res->code || '') . ']' );
       # }
    }

    return $self;
}

1;
__END__

=head1 NAME
SOMI::Metrics::Report::SupportPrometheus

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
