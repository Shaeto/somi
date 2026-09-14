package SOMI::Log;

use strict;
use warnings;

use parent 'Mojo::Log';

use SOMI::Const;

use Time::HiRes qw(time);

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);

    $self->format( \&_format );

    my $event = $self->{ event } // '';

    if (index($event, '.audit.') >= 0) {
      $self->path(SOMI::Const::AUDIT_LOG_FILE);
    }

    # временно
    $self->level('debug');

    return $self;
}

sub audit { shift->SUPER::_log(@_, 'audit') }

sub _format {
    my ( $time, $level ) = ( shift, shift );

    my ( $s, $m, $h, $day, $month, $year ) = localtime $time;
    $time = sprintf '%04d-%02d-%02d %02d:%02d:%08.5f', $year + 1900, $month + 1, $day, $h, $m,
      "$s." . ( ( split /\./, $time )[1] // 0 );
    return "[$time] [$$] [$level] " . join( ' ', @_ ) . "\n";
}

1;
__END__

=head1 NAME
SOMI::Log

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
