package SOMI::CLI::Check::RouterBoot;

# check for power outages and crashes

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

sub priority {
    return 50;
}

sub group {
    return 'router';
}

sub description {
    return 'Router startup history';
}

sub run {
    my $self = shift;

    require SOMI::Logs::History;

    # read router boot logs for last 24h
    my $t       = time - 24 * 60 * 60;
    my $dlh     = SOMI::Logs::History->new( { module => 'boot', start_time => ( $t * 1000 ) } );
    my $dlh_res = $dlh->messages();

    my $boot_log;
    if ( defined($dlh_res) && exists( $dlh_res->{value} ) && exists( $dlh_res->{value}->{boot} ) ) {
        $boot_log = $dlh_res->{value}->{boot};
    }

    if ( defined($boot_log) ) {
        my $boots = {};

        # read SOMI::Logs::History to understand my alg
        foreach my $l ( @{$boot_log} ) {

            # get pid
            if ( $l->{m} =~ /PID:\s+(\d+)/ ) {
                my $pid = $1;
                if ( $l->{m} =~ /BOOT/ ) {
                    $boots->{$pid} = { b => $l->{t} };
                }
                elsif ( $l->{m} =~ /SHUTDOWN/ ) {
                    $boots->{$pid}->{s} = $l->{t} if exists( $boots->{$pid} );
                }
            }
        }

        # okay now analyze boot/shutdown entries
        my $num_boots = scalar( keys( %{$boots} ) );
        if ( $num_boots > 0 ) {
            $self->warn( 'number of the software reboots', "for last 24h somid booted $num_boots time(s)" );

            my $num_crashes = 0;
            while ( my ( $key, $value ) = each %{$boots} ) {
                if ( !exists( $value->{s} ) ) {

                    # check if router is still running
                    my $exe = readlink "/proc/$key/exe";
                    if ( !defined($exe) || $exe !~ /somid$/ ) {
                        $num_crashes++;
                    }
                }
            }
            if ($num_crashes) {
                $self->warn( 'number of possible crashes', "found $num_crashes possible crashes" );
            }
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::RouterBoot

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
