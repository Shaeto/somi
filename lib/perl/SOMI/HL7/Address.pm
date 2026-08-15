package SOMI::HL7::Address;

use strict;
use warnings;

use parent 'SOMI::Address';

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

sub url {
    my $self = shift;

    return $self->{_url} if ( !exists( $self->{_scheme} ) );

    my $url_ = $self->scheme . '://';

    $url_ .= $self->host;

    my $port_ = $self->port;
    $url_ .= ':' . $port_ if length($port_);

    return $url_;
}

sub secure {
    my $self = shift;

    return 1 if $self->SUPER::secure;

    my $s = $self->scheme;

    return 1 if 'hl7s' eq $s;

    return 0;
}

1;
__END__

=head1 NAME
SOMI::HL7::Address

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
