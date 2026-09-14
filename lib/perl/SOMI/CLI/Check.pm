package SOMI::CLI::Check;

use strict;
use warnings;

#### Class Methods ####

sub new {
    my $class = shift;
    my $cli   = shift;

    my $self = {
        _cli   => $cli,
        _state => {}
    };

    bless $self, ref $class || $class;
    return $self;
}

# set check module priority (0..100)
# 0 is highest priority
sub priority {
    return 99;
}

# return check module group
sub group {
    return 'unknown';
}

# return check module description
sub description {
    return 'unknown';
}

# get access to main CLI engine
sub cli {
    my $self = shift;

    return $self->{_cli};
}

# add new state or return existing records according to $group name
# [(subject, message, fixable), ... ]
sub state {
    my $self    = shift;
    my $level   = shift;
    my $subject = shift;
    my $message = shift;
    my $fixable = shift || 0;

    return undef unless defined($level) && length($level);

    if ( !exists( $self->{_state}->{$level} ) ) {
        $self->{_state}->{$level} = [];
    }

    if ( !defined($subject) || !defined($message) ) {
        return $self->{_state}->{$level};
    }

    push( @{ $self->{_state}->{$level} }, [ $subject, $message, $fixable ] );

    return $self;
}

# add new informational state
# OR return existing records if caller want array
sub info {
    my $self    = shift;
    my $subject = shift;
    my $message = shift;

    return $self->state( 'info', $subject, $message, 0 );
}

# add new warning state
# OR return existing records if caller want array
sub warn {
    my $self    = shift;
    my $subject = shift;
    my $message = shift;
    my $fixable = shift || 0;

    return $self->state( 'warn', $subject, $message, $fixable );
}

# add new error state
# OR return existing records if caller want array
sub error {
    my $self    = shift;
    my $subject = shift;
    my $message = shift;
    my $fixable = shift || 0;

    return $self->state( 'error', $subject, $message, $fixable );
}

# overwrite this method in child
sub run {
    my $self = shift;

    return $self;
}

1;

__END__

=head1 NAME

SOMI::CLI::Check - базовый класс для модулей проверки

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
