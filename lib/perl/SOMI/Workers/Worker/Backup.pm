package SOMI::Workers::Worker::Backup;

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::Cronvalidate;
#use SOMI::Utils::Backup;
use SOMI::Utils::Config;

use parent 'SOMI::Workers::Worker';

sub new { shift->SUPER::new(@_) }

sub run {
    my $self = shift;
    my $man  = shift;

    my $opt_file = SOMI::Const::CONF_PATH . '/backup_options.cfg';
    my $d        = SOMI::Utils::Config->load($opt_file);

    my $backup_schedule     = '';
    my $use_backup_schedule = '';
    my $count_backups       = 0;

    if ($d) {
        $backup_schedule     = $d->config('schedule')      if ( $d->config('schedule') );
        $use_backup_schedule = $d->config('use_schedule')  if ( $d->config('use_schedule') );
        $count_backups       = $d->config('count_backups') if ( $d->config('count_backups') );
    }

    if ( $use_backup_schedule eq '1' ) {

        $self->log->debug( "Check backup schedule:" . $backup_schedule );
        my $t = SOMI::Utils::Cronvalidate->new($backup_schedule);
        if ( $t->validate_time ) {
            $self->log->info( "Create archive by schedule:" . $backup_schedule );
#            SOMI::Utils::Backup::makeBackup();
            if ( $count_backups =~ /^\d+$/ && $count_backups > 0 ) {
                $self->log->info( "Remove old backup files:" . $count_backups );
#                SOMI::Utils::Backup::removeOldBackups($count_backups);
            }
        }

    }

    $self->status( "backup", "success" );

    return;
}

sub status {
    my $self = shift;

    $self->log->debug('Backup worker return status');

    return ( "You asked me " . $self->stash->{status_counter}++ . "times", "success" );
}

1;
__END__

=head1 NAME
SOMI::Workers::Worker::Backup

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
