package SOMI::Workers::Worker::Workflow;

use strict;
use warnings;

use SOMI::Lib;
use SOMI::Utils::Cronvalidate;
use SOMI::Dicom;

use parent 'SOMI::Workers::Worker';

sub new { shift->SUPER::new(@_) }

sub run {
    my $self = shift;
    my $man  = shift;

#    my $event_uid = SOMI::Dicom::newUid();

#    my $event_dir = SOMI::Const::EVENTS_PATH . '/' . $event_uid;
#    mkdir $event_dir;

#    my $works = HL7Workflow->new(
#        {
#            'event-uid'  => $event_uid,
#            'event-name' => 'SCHEDULED-EVENT'
#        }
#    );

#    $logger->debug("Start workflow tasks on schedule.");
#    if ($works) {
#        $works->perform_schedule_works();
#    }

#    $works->remove_event_dir();

    return;
}

sub status {
    my $self = shift;

    $self->log->debug('Workflow worker return status');

    return ( "You asked me " . $self->stash->{status_counter}++ . "times", "success" );
}

1;
__END__

=head1 NAME
SOMI::Workers::Worker::Workflow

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
