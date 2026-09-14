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
