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
