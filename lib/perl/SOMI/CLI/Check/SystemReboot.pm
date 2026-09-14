package SOMI::CLI::Check::SystemReboot;

# check history of system reboots

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use POSIX qw(time);
use DateTime::Format::Strptime;

sub priority {
    return 50;
}

sub group {
    return 'system';
}

sub description {
    return 'check history of system reboots';
}

sub run {
    my $self = shift;

    my %boots;

    my $strp1 = DateTime::Format::Strptime->new( pattern => '%A %B %d %T %Y' );

    my $wmsg;
    my $fwarn = 0;
    my $n     = 1;

    my $last_time = time() - 24 * 60 * 60;

    # analyse system reboots for last 24h
    if ( !open( F, "/usr/bin/last -F reboot|" ) ) {
        $self->error( 'reboot info', "failed to run /usr/bin/last command" );
        return $self;
    }

    while (<F>) {
        chomp;
        next if $_ =~ /^wtmp begins/;
        next unless $_;

        my $boot_epoch;

        if ( $_ =~ /^reboot\s+system boot\s+[^\s]+\s+(.+) - (.+) \(.*/ ) {
            my $stamp = $strp1->parse_datetime($2);
            if ( !defined($stamp) ) {
                if ( !$fwarn ) {
                    $self->warn( 'reboot info', qq(Failed to parse event $n date/time\n) );
                }
                next;
            }
            $boot_epoch = $stamp->epoch;
        }
        elsif ( $_ =~ /^reboot\s+system boot\s+[^\s]+\s+(.+) still running/ ) {
            $boot_epoch = time;
        }
        else {
            if ( !$fwarn ) {
                $self->warn( 'reboot info', qq(Failed to parse 'last boot' record $n : $_\n) );
            }
            next;
        }

        last if ( $boot_epoch < $last_time );

        $boots{$boot_epoch} = 1;
        $n++;
    }
    close(F);

    my $num_reboots = scalar( keys(%boots) );

    if ( $num_reboots > 1 ) {
        $self->warn( 'reboot info', "$num_reboots reboots for last 24h" );
    }
    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SystemReboot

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
