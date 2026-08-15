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
