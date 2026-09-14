package SOMI::Workers;

use strict;
use warnings;

use parent 'SOMI::Base';

use Mojo::Loader qw(data_section load_class);

use SOMI::Utils::Stash;
use SOMI::Const;

use SOMI::Model::Storages;
use SOMI::Model::Router;

use POSIX       qw(strftime);
use Time::HiRes qw( clock_gettime CLOCK_MONOTONIC );

use Fcntl qw(:flock);

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new(@_);
    my $params = shift // {};

    my $workers_stage = exists( $params->{stage} ) ? $params->{stage} : 'workers';
    my $workers_def   = 'workerTable';

    my $workers = $self->load_workers($workers_def);

    if ( !defined $workers ) {
        $self->log->error("Failed to load workers from $workers_def!");
        return undef;
    }

    my $stash_path = exists( $params->{stash_path} ) ? $params->{stash_path} : SOMI::Const::STASH_PATH;

    my $stash_file_path = "$stash_path/$workers_stage.stage";
    my $config_file_path = "$stash_path/workers.config";

    my %stash;
    tie %stash, 'SOMI::Utils::Stash', $stash_file_path;

    my %params;
    tie %params, 'SOMI::Utils::Stash', $config_file_path;

    @{$self}{keys %$_} = values %$_ for {
        _workers     => $workers,
        _config_file => $workers_def,
        _stash       => \%stash,
        _stash_path  => $stash_path,
        _params      => \%params
    };

    return $self;
}

# destructor
sub DESTROY {

    # destructor
    my $self = shift;

    untie %{ $self->{_stash} };
    untie %{ $self->{_params} };
}

sub load_workers {
    my $self = shift;
    my $workers_def = shift;

    my $conf = $self->config;

    return undef unless defined $conf;

    my $ws = {};

    my ($entries, $cond) = $conf->get_table($workers_def);
    return undef unless defined($entries);

    my $n  = scalar(@$entries);

    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my ($id, $r) = ($entries->[$i]->{id}, $entries->[$i]->{value});

        my $uid   = $r->{'uid'};
        my $class = $r->{'wclass'};

        if ( defined $uid && length $uid ) {
            my $type     = $r->{'type'};
            my $name     = $r->{'name'} // '';
            my $schedule = $r->{'schedule'} // 0;
            my $enabled  = $r->{'enabled'}  // 0;

            $type = 'worker' unless defined $type && length $type;

            my $w  = { name => $name, type => $type, class => $class, schedule => $schedule, enabled => $enabled };

            $w->{config} = $r->{'config'} // {};
            $ws->{$uid} = $w;
        }
    }

    return $ws;
}

# workers manager data persistence
sub stash {
    my $self = shift;

    return $self->{_stash};
}

sub worker {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined $uid && exists $self->{_workers}->{$uid};

    my $workspace = $self->{_workers}->{$uid};

    my $class_name = $workspace->{class};
    my $e          = load_class $class_name;

    if ($e) {
        $self->log->error("Failed to load worker class $class_name ($e)!");
        return undef;
    }

    my $wparams = $self->params( { uid => $uid } );
    $wparams->{ stash_path } = $self->{ _stash_path };
    my $wconfig = $self->inherit_params($wparams);
    my $worker = $class_name->new( $uid, $wconfig );

    if ( !$worker ) {
        $self->log->error("Failed to initialize worker class $class_name!");
        return undef;
    }

    return $worker;
}

sub exists {
    my $self = shift;
    my $uid  = shift;

    return 1 if exists( $self->{_workers}->{$uid} );

    return 0;
}

sub uid {
    my $self = shift;
    my $id   = shift;

    my $num = $self->num;

    return undef unless defined $id && $id >= 0 && $id < $num;

    my $uid = ( keys( %{ $self->{_workers} } ) )[$id];

    return $uid;
}

sub type {
    my $self = shift;
    my $id   = shift;

    my $uid = $self->uid($id);

    return '' unless defined $uid;

    return $self->{_workers}->{$uid}->{type};
}

sub class {
    my $self = shift;
    my $id   = shift;

    my $uid = $self->uid($id);

    return '' unless defined $uid;

    return $self->{_workers}->{$uid}->{class};
}

sub schedule {
    my $self = shift;
    my $id   = shift;

    my $uid = $self->uid($id);

    return -1 unless defined $uid;

    return $self->{_workers}->{$uid}->{schedule};
}

sub params {
    my $self = shift;
    my $id   = shift;

    my $uid;

    if ( ref($id) eq 'HASH' ) {
        $uid = $id->{uid};
    }
    else {
        $uid = $self->uid($id);
    }

    return {} unless defined $uid;

    if ( !exists( $self->{_params}->{$uid} ) ) {

        # load default configs from workers definition

        my $xcfg = {};

        my $cfg = $self->{_workers}->{$uid}->{config};
        foreach my $pname ( keys( %{$cfg} ) ) {
            $xcfg->{$pname} = $cfg->{$pname};
        }

        $self->{_params}->{$uid} = $xcfg;
    }

    return $self->{_params}->{$uid};
}

sub name {
    my $self = shift;
    my $id   = shift;

    my $uid = $self->uid($id);

    return -1 unless defined $uid;

    return $self->{_workers}->{$uid}->{name};
}

sub enabled {
    my $self = shift;
    my $id   = shift;

    my $uid = $self->uid($id);

    return 0 unless defined $uid;

    return 0 unless $self->{_workers}->{$uid}->{enabled};

    return 1 unless exists( $self->{_params}->{$uid} ) && exists( $self->{_params}->{$uid}->{enabled} );

    return $self->{_params}->{$uid}->{enabled};
}

# change worker parameters by UID!
sub change {
    my $self   = shift;
    my $uid    = shift;
    my $params = shift;

    return 0 unless defined $uid && exists $self->{_workers}->{$uid};

    return 0 unless defined $params && ref($params) eq 'HASH';

    $self->{_params}->{$uid} = {} unless exists $self->{_params}->{$uid};

    my $changed = 0;

    if ( exists( $params->{enabled} ) ) {
        my $value = $params->{enabled} > 0 ? 1 : 0;

        if ( !exists( $self->{_params}->{$uid}->{enabled} ) || $self->{_params}->{$uid}->{enabled} ne $value ) {
            $self->{_params}->{$uid}->{enabled} = $value;
            $changed = 1;
        }
    }

    if ( exists( $params->{config} ) ) {
        my $pcfg = $params->{config};
        my $xcfg = $self->{_params}->{$uid};

        if ( ref($pcfg) eq 'HASH' ) {
            foreach my $pname ( keys( %{$pcfg} ) ) {
                if ( ref( $pcfg->{$pname} ) eq 'HASH' ) {
                    $xcfg->{$pname} = $pcfg->{$pname};
                }
                else {
                    if ( !exists $xcfg->{$pname} ) {
                        $xcfg->{$pname} = { type => 'number', description => 'new parameter' };
                        $changed = 1;
                    }
                    else {
                        $changed = 1 if !exists( $xcfg->{$pname}->{value} ) || $xcfg->{$pname}->{value} ne $pcfg->{$pname};
                    }
                    $xcfg->{$pname}->{value} = $pcfg->{$pname};
                }
            }
        }
    }

    return 1;
}

sub num {
    my $self = shift;

    return scalar( keys %{ $self->{_workers} } );
}

sub config {
    my $self = shift;

    return $self->{_config} if exists( $self->{_config} ) && defined( $self->{_config} );

    my $somi = SOMI::Model::Router->new;
    my $config = $somi->config;

    if ( !defined($config) ) {
        $self->log->warn( 'Failed to connect to the local router configuration' );
        return undef;
    }

    $self->log->info('Opened connection to configuration');

    $self->{_config} = $config;

    return $config;
}

sub storages {
    my $self = shift;

    return $self->{_storages} if exists( $self->{_storages} ) && defined( $self->{_storages} );

    my $storages = SOMI::Model::Storages->new();

    if ($storages) {
        $self->log->info( 'Opened storage manager [' . $storages->num . ' storages]' );
    }
    else {
        $self->log->warn('Failed to open storage manager, can continue');
    }

    $self->{_storages} = $storages;

    return $storages;
}

sub run {
    my $self   = shift;
    my $params = shift;

    $self->log->warn('starting worker manager service');

    $self->log->info('Counting number of Workers');

    my $num_workers = 0;

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        if ( $self->type($i) eq 'worker' ) {
            $num_workers++;
        }
    }

    $self->log->warn("Found $num_workers workers");

    $self->stash->{scheduler}           = {} unless exists $self->stash->{scheduler};
    $self->stash->{scheduler}->{worker} = {} unless exists $self->stash->{scheduler}->{worker};

    my $known_worker_uid = {};

    my $status = 1;

    # check last run time and call worker code if necessary
    for ( my $i = 0 ; $i < $self->num ; $i++ ) {

        # skip non worker workers
        next unless $self->type($i) eq 'worker';

        my $worker_uid = $self->uid($i);

        $known_worker_uid->{$worker_uid} = $i;

        my $worker_enabled  = $self->enabled($i);
        my $worker_name     = $self->name($i);
        my $worker_class    = $self->class($i);
        my $worker_schedule = $self->schedule($i);

        if ( !$worker_enabled ) {
            $self->log->warn("worker $worker_uid ($worker_name, $worker_class) is disabled, skip it");
            next;
        }

        if ( $worker_schedule <= 0 ) {
            $self->log->warn("worker $worker_uid ($worker_name, $worker_class) has wrong schedule [$worker_schedule], skip it");
            next;
        }

        $self->stash->{scheduler}->{worker}->{$worker_uid} = {} if !exists $self->stash->{scheduler}->{worker}->{$worker_uid};

        my $worker_run_env = $self->stash->{scheduler}->{worker}->{$worker_uid};

        my ( $last_run_time, $last_run_mtime ) = ( 0, 0 );

        $last_run_time  = $worker_run_env->{last_run_time}  if exists $worker_run_env->{last_run_time};
        $last_run_mtime = $worker_run_env->{last_run_mtime} if exists $worker_run_env->{last_run_mtime};

        my $current_time  = time;
        my $current_mtime = clock_gettime(CLOCK_MONOTONIC);

        if ( $last_run_mtime > $current_mtime ) {

            # is server rebooted ?
            $worker_run_env->{last_run_time}  = $current_time;
            $worker_run_env->{last_run_mtime} = $current_mtime;
        }

        my $next_run_time  = $last_run_time + $worker_schedule;
        my $next_run_mtime = $last_run_mtime + $worker_schedule;

        if ( $next_run_mtime > $current_mtime ) {
            $self->log->info( "worker $worker_uid ($worker_name, $worker_class) will be run at "
                  . strftime( "%a %b %e %H:%M:%S %Y", localtime($next_run_time) )
                  . ", skip it" );
            next;
        }

        $worker_run_env->{last_run_time}  = $current_time;
        $worker_run_env->{last_run_mtime} = $current_mtime;

        eval {
            my $worker = $self->worker($worker_uid);

            if ( !$worker ) {
                $self->log->error("Failed to load worker $worker_uid ($worker_name, $worker_class), skip it");
                $status = 0;
                next;
            }

            $self->log->warn("run worker $worker_uid ($worker_name, $worker_class)...");
            my $worker_result = $worker->run( $self, $params );

            $self->log->warn(
                "worker $worker_uid ($worker_name, $worker_class) is finished, status is [" . join( ', ', $worker->status ) . "]" );
        };
        $self->log->error("failed to run $worker_uid: $@") if $@;
    }

    if ( exists $self->stash->{scheduler}->{worker} ) {

        # remove schedule info for non existing (mb deleted?) workers
        while ( my ( $uid, $dvalue ) = each %{ $self->stash->{scheduler}->{worker} } ) {
            if ( !exists $known_worker_uid->{$uid} ) {
                $self->log->warn("remove last run time for worker $uid");
                delete $self->stash->{scheduler}->{worker}->{$uid};
            }
        }
    }
    return $status;
}

1;
__END__

=head1 NAME
SOMI::Workers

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
