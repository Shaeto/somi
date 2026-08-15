package SOMI::Model::HL7Queue;

use strict;
use warnings;

use SOMI::Model::Router;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # dummy properties
    my $self = { _config => undef };

    bless $self, $class;
    return $self;
}

sub timeToExpire {
    my $self  = shift;
    my $value = shift;

    my $config = SOMI::Model::Router->new->config;

    return undef unless defined($config);

    if ( defined($value) ) {
        return $config->set_scalar( 'hl7RouteTimeToExpire', $value );
    }

    return $config->get_scalar('hl7RouteTimeToExpire');
}

1;
__END__

=head1 NAME
SOMI::Model::HL7Queue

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
