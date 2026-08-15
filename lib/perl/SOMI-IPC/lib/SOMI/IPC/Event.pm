package SOMI::IPC::Event;

use SOMI::IPC;    # bootstraps IPC.xs

use strict;
use warnings;

#

sub hl7_file_path {
    my $self = shift;

    return $self->path('message.hl7');
}

sub dcm_file_path {
    my $self = shift;

    return $self->path('dataset.dcm');
}

sub xml_file_path {
    my $self = shift;

    return $self->path('message.xml');
}

sub json_file_path {
    my $self = shift;

    return $self->path('message.json');
}

1;
__END__

=head1 NAME
SOMI::IPC::Event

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
