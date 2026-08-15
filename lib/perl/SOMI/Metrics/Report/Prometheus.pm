package SOMI::Metrics::Report::Prometheus;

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

        my $ua = Mojo::UserAgent->new;
        my $tx = $ua->insecure(1)->post( $url, { 'Content-Type' => 'text/plain' }, $data );

        if ( !$tx->res->is_success ) {
            $self->log->error(
                "Failed to push metrics to $url: " . ( $tx->res->body || '' ) . ' [' . ( $tx->res->code || '' ) . ']' );
        }
    }

    return $self;
}

1;
__END__

=head1 NAME
SOMI::Metrics::Report::Prometheus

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
