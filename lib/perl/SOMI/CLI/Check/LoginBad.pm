package SOMI::CLI::Check::LoginBad;

# find number of failed terminal logins for last 24h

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
    return 'security';
}

sub description {
    return 'check failed terminal logins for last 24h';
}

sub run {
    my $self = shift;

    my ( %lastb, %hostb );
    my $n = 1;

    my $strp1 = DateTime::Format::Strptime->new( pattern => '%A %B %d %T %Y' );

    my $last_time = time() - 24 * 60 * 60;

    # analyse system reboots for last 24h
    if ( !open( F, "/usr/bin/lastb -F|" ) ) {
        $self->error( 'bad logins', "failed to run /usr/bin/lastb command" );
        return $self;
    }

    while (<F>) {
        chomp;
        next if $_ =~ /^btmp begins/;
        next unless $_;

        if ( $_ !~ /^([^\s]+)\s+([^\s]+)\s+([^\s]+)\s+(.+) - (.+) \(.*/ ) {
            $self->warn( 'bad logins', qq(Failed to parse 'last failed boot' record $n\n) );
            next;
        }

        my $stamp = $strp1->parse_datetime($4);
        if ( !defined($stamp) ) {
            $self->warn( 'bad logins', qq(Failed to parse event $n date/time\n) );
            next;
        }
        last if ( $stamp->epoch < $last_time );

        $lastb{ $stamp->epoch } = "$1 $2 $3";
        $hostb{$3} = "$1 $2 $3";
        $n++;
    }
    close(F);

    my $num_lastb = scalar( keys(%lastb) );
    my $num_hostb = scalar( keys(%hostb) );

    if ( $num_lastb > 0 ) {
        $self->warn( 'bad logins', "found $num_lastb failed login attempts from $num_hostb different hosts" );
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::LoginBad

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
