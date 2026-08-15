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
