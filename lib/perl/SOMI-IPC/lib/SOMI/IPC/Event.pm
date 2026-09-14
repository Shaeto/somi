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
