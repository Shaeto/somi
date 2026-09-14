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
