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
