package SOMI::Metrics::ConfigScalar;

use strict;
use warnings;

use parent 'SOMI::Metrics::Metric';

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

sub run {
    my $self = shift;
    my $man  = shift;

    my $config = $man->config;

    if ( !defined($config) ) {
        $self->log->error('Failed to connect to config interface of the router');
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    my $key   = $self->config->{scalar}->{value};
    my $value = $config->get_scalar($key);

    if ( !defined $value ) {
        $self->log->error("Failed to read $key");
        $self->status( 'FAILED [config]', "error" );
        return;
    }

    $self->metric($value);

    return;
}

1;
__END__

=head1 NAME
SOMI::Metrics::ConfigScalar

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
