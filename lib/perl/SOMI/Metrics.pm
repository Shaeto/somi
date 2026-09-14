package SOMI::Metrics;

use strict;
use warnings;

use Data::Dumper;

use Mojo::Log;

use SOMI::Const;

use POSIX       qw(strftime);
use Time::HiRes qw( clock_gettime CLOCK_MONOTONIC );

use parent 'SOMI::Workers';

#### Class Methods ####

sub new {
    return shift->SUPER::new(@_);
}

sub run {
    my $self   = shift;
    my $params = shift;

    $self->log->info('starting metrics manager service');

    $self->log->debug('Counting number of Metrics');

    my ( $num_metrics, $num_reporters ) = ( 0, 0 );

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        if ( $self->type($i) eq 'metric' ) {
            $num_metrics++;
        }
        elsif ( $self->type($i) eq 'reporter' ) {
            $num_reporters++;
        }
    }

    $self->log->info("Found $num_metrics Metrics and $num_reporters Reporters");

    $self->stash->{scheduler}           = {} unless exists $self->stash->{scheduler};
    $self->stash->{scheduler}->{metric} = {} unless exists $self->stash->{scheduler}->{metric};

    my $known_metric_uid = {};

    my ( $status, $result ) = ( 1, {} );

    # check last run time and call metric code if necessary
    for ( my $i = 0 ; $i < $self->num ; $i++ ) {

        # skip non metric workers
        next unless $self->type($i) eq 'metric';

        my $metric_uid = $self->uid($i);

        $known_metric_uid->{$metric_uid} = $i;

        my $metric_enabled  = $self->enabled($i);
        my $metric_name     = $self->name($i);
        my $metric_class    = $self->class($i);
        my $metric_schedule = $self->schedule($i);

        if ( !$metric_enabled ) {
            $self->log->info("Metric $metric_uid ($metric_name, $metric_class) is disabled, skip it");
            next;
        }

        if ( $metric_schedule <= 0 ) {
            $self->log->info("Metric $metric_uid ($metric_name, $metric_class) has wrong schedule [$metric_schedule], skip it");
            next;
        }

        $self->stash->{scheduler}->{metric}->{$metric_uid} = {} if !exists $self->stash->{scheduler}->{metric}->{$metric_uid};

        my $metric_run_env = $self->stash->{scheduler}->{metric}->{$metric_uid};

        my ( $last_run_time, $last_run_mtime ) = ( 0, 0 );

        $last_run_time  = $metric_run_env->{last_run_time}  if exists $metric_run_env->{last_run_time};
        $last_run_mtime = $metric_run_env->{last_run_mtime} if exists $metric_run_env->{last_run_mtime};

        my $current_time  = time;
        my $current_mtime = clock_gettime(CLOCK_MONOTONIC);

        if ( $last_run_mtime > $current_mtime ) {

            # is server rebooted ?
            $metric_run_env->{last_run_time}  = $current_time;
            $metric_run_env->{last_run_mtime} = $current_mtime;
        }

        my $next_run_time  = $last_run_time + $metric_schedule;
        my $next_run_mtime = $last_run_mtime + $metric_schedule;

        if ( $next_run_mtime > $current_mtime ) {
            $self->log->info( "Metric $metric_uid ($metric_name, $metric_class) will be run at "
                  . strftime( "%a %b %e %H:%M:%S %Y", localtime($next_run_time) )
                  . ", skip it" );
            next;
        }

        $metric_run_env->{last_run_time}  = $current_time;
        $metric_run_env->{last_run_mtime} = $current_mtime;

        eval {
            my $metric = $self->worker($metric_uid);

            if ( defined($metric) ) {

                $self->log->debug("run metric $metric_uid ($metric_name, $metric_class)...");
                my $metric_result = $metric->run( $self, $params );

                my $m = $metric->metric;

                if ( ref($m) eq 'HASH' ) {
                    $self->log->info( "metric $metric_uid ($metric_name, $metric_class) is finished, status is ["
                          . join( ', ', map { "$_ => $m->{$_}" } keys %{$m} )
                          . "]" );

                    if ( exists( $m->{name} ) ) {
                        $result->{ $m->{name} } = $m;
                    }
                }
            }
            else {
                $self->log->error("Failed to load metric $metric_uid ($metric_name, $metric_class), skip it");
            }
        };
        $self->log->error("failed to run $metric_uid: $@") if $@;
    }

    if ( scalar( keys( %{$result} ) ) ) {

        # call all reporters if we have results
        for ( my $i = 0 ; $i < $self->num ; $i++ ) {

            # skip non reporter workers
            next unless $self->type($i) eq 'reporter';

            # skip disabled reporters
            next unless $self->enabled($i);

            my $reporter_uid = $self->uid($i);

            $known_metric_uid->{$reporter_uid} = $i;

            my $reporter_enabled = $self->enabled($i);
            my $reporter_name    = $self->name($i);
            my $reporter_class   = $self->class($i);

            if ( !$reporter_enabled ) {
                $self->log->info("Reporter $reporter_uid ($reporter_name, $reporter_class) is disabled, skip it");
                next;
            }

            eval {
                my $reporter = $self->worker($reporter_uid);

                if ( !$reporter ) {
                    $self->log->error("Failed to load reporter $reporter_uid ($reporter_name, $reporter_class), skip it");
                }
                else {
                    $self->log->debug("run reporter $reporter_uid ($reporter_name, $reporter_class)...");
                    my $reporter_result = $reporter->run($result);
                }
            };
        }
    }

    if ( exists $self->stash->{scheduler}->{metric} ) {

        # remove schedule info for non existing (mb deleted?) metrics
        while ( my ( $uid, $dvalue ) = each %{ $self->stash->{scheduler}->{metric} } ) {
            if ( !exists $known_metric_uid->{$uid} ) {
                $self->log->warn("remove last run time for metric $uid");
                delete $self->stash->{scheduler}->{metric}->{$uid};
            }
        }
    }
    return $status;
}

1;
__END__

=head1 NAME
SOMI::Metrics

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
