package SOMI::Metrics::Report::DB;

use strict;
use warnings;

use parent 'SOMI::Metrics::Report';

use POSIX qw(strftime);
use SOMI::Conf::DB;

# inherit class constructor
sub new { shift->SUPER::new(@_) }

sub run {
    my $self    = shift;
    my $metrics = shift;

    my ( $dbh, $db_err_str ) = SOMI::Conf::DB::connect();

    if ( !defined($dbh) ) {
        $db_err_str = "" unless defined($db_err_str);
        $self->log->error("Failed to connect to database: $db_err_str");
        return $self;
    }

    my $stmt = $dbh->prepare('insert into statistics.sensor_data (time, name, reading) values (?, ?, ?)');

    foreach my $m ( values( %{$metrics} ) ) {
        my $sensor_name    = $m->{name};
        my $sensor_type    = $m->{type};
        my $sensor_reading = $m->{value};

        if ( $sensor_type eq 'counter' ) {
            my $prev_sensor_reading = $self->stash->{"sensor_name_last_reading"} || $sensor_reading;
            if ( $prev_sensor_reading > $sensor_reading ) {
                $sensor_reading = 0.0;
            }
            else {
                $sensor_reading = $sensor_reading - $prev_sensor_reading;
            }
        }
        else {
            # gauge ?
            # nothing to do
        }
        $stmt->execute( POSIX::strftime( '%Y-%m-%d %T', localtime ), $sensor_name, $sensor_reading );
    }

    $dbh->disconnect;

    return $self;
}

1;
__END__

=head1 NAME
SOMI::Metrics::Report::DB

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
