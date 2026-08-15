package SOMI::Workers::Worker::Test;

use strict;
use warnings;

use parent 'SOMI::Workers::Worker';

sub new { shift->SUPER::new(@_) }

sub run {
    my $self = shift;
    my $man  = shift;

    return ( 1, 666.0 );
}

sub status {
    my $self = shift;

    $self->log->debug('test worker return status');

    return ( "You asked me " . $self->stash->{status_counter}++ . " times", "success" );
}

1;
__END__

=head1 NAME
SOMI::Workers::Worker::Test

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
