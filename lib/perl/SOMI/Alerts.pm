package SOMI::Alerts;

use strict;
use warnings;

use Mojo::Log;

use SOMI::Const;

use POSIX       qw(strftime);
use Time::HiRes qw( clock_gettime CLOCK_MONOTONIC );

use parent 'SOMI::Workers';

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);

    return undef unless $self;

    return $self;
}

sub run {
    my $self   = shift;
    my $params = shift;

    $self->log->warn('starting alerts work manager service');

    $self->log->info('Counting number of Alerts');

    my $num_alerts = 0;

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        if ( $self->type($i) eq 'alert' ) {
            $num_alerts++;
        }
    }

    $self->log->warn("Found $num_alerts Alerts");

    $self->stash->{scheduler}          = {} unless exists $self->stash->{scheduler};
    $self->stash->{scheduler}->{alert} = {} unless exists $self->stash->{scheduler}->{alert};

    my $known_alert_uid = {};

    my $status = 1;

    # check last run time and call alert code if necessary
    for ( my $i = 0 ; $i < $self->num ; $i++ ) {

        # skip non alert workers
        next unless $self->type($i) eq 'alert';

        my $alert_uid = $self->uid($i);

        $known_alert_uid->{$alert_uid} = $i;

        my $alert_enabled  = $self->enabled($i);
        my $alert_name     = $self->name($i);
        my $alert_class    = $self->class($i);
        my $alert_schedule = $self->schedule($i);

        if ( !$alert_enabled ) {
            $self->log->warn("Alert $alert_uid ($alert_name, $alert_class) is disabled, skip it");
            next;
        }

        if ( $alert_schedule <= 0 ) {
            $self->log->warn("Alert $alert_uid ($alert_name, $alert_class) has wrong schedule [$alert_schedule], skip it");
            next;
        }

        $self->stash->{scheduler}->{alert}->{$alert_uid} = {} if !exists $self->stash->{scheduler}->{alert}->{$alert_uid};

        my $alert_run_env = $self->stash->{scheduler}->{alert}->{$alert_uid};

        my ( $last_run_time, $last_run_mtime ) = ( 0, 0 );

        $last_run_time  = $alert_run_env->{last_run_time}  if exists $alert_run_env->{last_run_time};
        $last_run_mtime = $alert_run_env->{last_run_mtime} if exists $alert_run_env->{last_run_mtime};

        my $current_time  = time;
        my $current_mtime = clock_gettime(CLOCK_MONOTONIC);

        if ( $last_run_mtime > $current_mtime ) {

            # is server rebooted ?
            $alert_run_env->{last_run_time}  = $current_time;
            $alert_run_env->{last_run_mtime} = $current_mtime;
        }

        my $next_run_time  = $last_run_time + $alert_schedule;
        my $next_run_mtime = $last_run_mtime + $alert_schedule;

        if ( $next_run_mtime > $current_mtime ) {
            $self->log->info( "Alert $alert_uid ($alert_name, $alert_class) will be run at "
                  . strftime( "%a %b %e %H:%M:%S %Y", localtime($next_run_time) )
                  . ", skip it" );
            next;
        }

        $alert_run_env->{last_run_time}  = $current_time;
        $alert_run_env->{last_run_mtime} = $current_mtime;

        eval {
            my $alert = $self->worker($alert_uid);

            if ( !$alert ) {
                $status = 0;
                die "Failed to load alert $alert_uid ($alert_name, $alert_class), skip it";
            }

            $self->log->warn("run alert $alert_uid ($alert_name, $alert_class)...");
            my $alert_result = $alert->run( $self, $params );

            $self->log->warn(
                "alert $alert_uid ($alert_name, $alert_class) is finished, status is [" . join( ', ', $alert->status ) . "]" );
        };
        $self->log->error("failed to run alert $alert_uid: $@") if $@;
    }

    if ( exists $self->stash->{scheduler}->{alert} ) {

        # remove schedule info for non existing (mb deleted?) alerts
        while ( my ( $uid, $dvalue ) = each %{ $self->stash->{scheduler}->{alert} } ) {
            if ( !exists $known_alert_uid->{$uid} ) {
                $self->log->warn("remove last run time for alert $uid");
                delete $self->stash->{scheduler}->{alert}->{$uid};
            }
        }
    }
    return $status;
}

1;
__END__

=head1 NAME
SOMI::Alerts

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
