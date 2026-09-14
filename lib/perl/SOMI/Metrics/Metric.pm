package SOMI::Metrics::Metric;

use strict;
use warnings;

use parent 'SOMI::Workers::Worker';

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

# get metric name
sub metric_name {
    my $self = shift;

    return 'unknown' unless exists( $self->config->{label} );

    return $self->config->{label}->{value};
}

# get metric type
# known types are gauge and counter
sub metric_type {
    my $self = shift;

    return 'gauge' unless exists( $self->config->{type} );

    return $self->config->{type}->{value};
}

sub metric {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_metric} = $value;
        return $self;
    }

    return undef unless exists( $self->{_metric} );

    return { type => $self->metric_type, name => $self->metric_name, value => $self->{_metric} };
}

1;

__END__

=head1 NAME
SOMI::Metrics::Metric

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
