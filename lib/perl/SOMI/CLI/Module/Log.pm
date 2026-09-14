package SOMI::CLI::Module::Log;

use strict;
use warnings;

use POSIX qw(strftime);
use File::Find;

use SOMI::Const;
use SOMI::Utils::Units;
use SOMI::Logs::History;

my $lex = [
    'log' => [
        'set' => {
            -handler => \&set_debug_all,
            level    => [ 'debug', 'informational', 'notification', 'warning', 'error', 'none' ]
        },
        'info' => {
            -handler => \&info_debug_all
        },
        'cid' => [
            'print' => {
                -handler => \&print_cids,
                dicom    => { -type => 'boolean', default => 'yes' },
                hl7      => { -type => 'boolean', default => 'yes' },
                last     => { -type => 'integer', -format => 'duration' },
                limit    => { -type => 'integer', default => '100' }
            },
        ],
        'print' => {
            -handler => \&print_debug_all,
            dicom    => { -type => 'boolean', default => 'yes' },
            hl7      => { -type => 'boolean', default => 'yes' },
            other    => { -type => 'boolean', default => 'yes' },
            last     => { -type => 'integer', -format => 'duration' },
            level    => [ 'debug', 'informational', 'notification', 'warning', 'error', 'none' ],
            limit    => { -type => 'integer', default => '1000' },
            cid      => { -type => 'integer' }
        }
    ]
];

my $root_log_nodes = {
    'storage' => ['logs.logStorages'],
    'hl7'     => ['logs.logHL7'],
    'system'  => ['logs.logSystem'],
    'dicom'   => [ 'logs.logDicomRules', 'logs.logDicomFilters', 'logs.logDicomRoutes', 'logs.logDicomAE' ]
};

sub getlex {
    return $lex;
}

sub print_cids {
    my $cli    = shift;
    my $params = shift || {};

    my ( $print_dicom, $print_hl7, $limit, $start_time ) = ( 1, 1, 100, undef );

    $print_dicom = $params->{dicom}           if exists( $params->{dicom} );
    $print_hl7   = $params->{hl7}             if exists( $params->{hl7} );
    $limit       = $params->{limit}           if exists( $params->{limit} );
    $start_time  = ( time - $params->{last} ) if exists( $params->{last} );

    my $lparams = {};

    if ( defined($limit) ) {
        $lparams->{limit} = $limit;
    }

    if ( defined($start_time) ) {
        $lparams->{start_time} = $start_time * 1000;
    }

    my ( $log, $dlh ) = ( undef, SOMI::Logs::History->new($lparams) );

    if ( $print_dicom && $print_hl7 ) {
        $log = $dlh->messages( { zone => 'cid' } );
    }
    elsif ($print_dicom) {
        $log = $dlh->messages( { zone => 'dicom_cid' } );
    }
    elsif ($print_hl7) {
        $log = $dlh->messages( { zone => 'hl7_cid' } );
    }
    else {
        return (1, '');
    }

    return (0, undef) unless defined($log) && ref($log) eq 'HASH';

    my @alog = map { @{ $log->{value}->{$_} } } keys( %{ $log->{value} } );
    @alog = sort { $a->{t} <=> $b->{t} } @alog;

    my $output = '';
    foreach my $l (@alog) {
        my $ms  = $l->{t} % 1000;
        my $mss = $ms != 0 ? sprintf( ".%d", $l->{t} % 1000 ) : '';
        $output .= POSIX::strftime( '%Y-%m-%d %H:%M:%S', localtime( int( $l->{t} / 1000 ) ) )
            . $mss . ' | '
            . $l->{cid} . ' | '
            . $l->{m} . "\n";
    }

    return (1, $output);
}

sub print_debug_all {
    my $cli    = shift;
    my $params = shift || {};

    my $lparams = {};

    if ( exists( $params->{last} ) ) {
        $lparams->{start_time} = ( time - $params->{last} ) * 1000;
    }

    if ( exists( $params->{cid} ) ) {
        $lparams->{cid} = $params->{cid};
    }

    if ( exists( $params->{dicom} ) ) {
        $lparams->{dicom} = $params->{dicom};
    }

    if ( exists( $params->{hl7} ) ) {
        $lparams->{hl7} = $params->{hl7};
    }

    if ( exists( $params->{limit} ) ) {
        $lparams->{limit} = $params->{limit};
    }

    if ( exists( $params->{level} ) ) {
        $lparams->{level} = $params->{level};
    }

    my ( $log, $dlh ) = ( undef, SOMI::Logs::History->new($lparams) );

    $log = $dlh->messages;

    return (0, undef) unless defined($log) && ref($log) eq 'HASH';

    my @alog = map { @{ $log->{value}->{$_} } } keys( %{ $log->{value} } );
    @alog = sort { $a->{t} <=> $b->{t} } @alog;

    my $output = '';
    foreach my $l (@alog) {
        my $ms  = $l->{t} % 1000;
        my $mss = $ms != 0 ? sprintf( ".%d", $l->{t} % 1000 ) : '';

        $output .= POSIX::strftime( '%Y-%m-%d %H:%M:%S', localtime( int( $l->{t} / 1000 ) ) ) . $mss . ' | ' . $l->{m} . "\n";
    }

    return (1, $output);
}

# todo: temporary sub
sub setlog4 {
    my $level = shift;

    my $log_filename = SOMI::Const::CONF_PATH . '/logger.cfg';

    if ( $level eq 'debug' ) {
        $level = 'DEBUG';
    }
    elsif ( $level eq 'informational' ) {
        $level = 'INFO';
    }
    elsif ( $level eq 'warning' ) {
        $level = 'WARN';
    }
    elsif ( $level eq 'error' ) {
        $level = 'ERROR';
    }
    elsif ( $level eq 'none' ) {
        $level = 'FATAL';
    }
    else {
        $level = 'WARN';
    }

    my $logger_cnf = '';

    open F, "<$log_filename" or return (0, undef);
    while ( my $line = <F> ) {
        chomp($line);

        if ( $line =~ /^(\w+\.rootLogger)\s+=\s+(\w+)\s*($|,.+$)/ ) {
            $line = "$1 = $level" . ( $3 ? $3 : '' );
        }
        elsif ( $line =~ /^(log4cplus\.logger\.[\.\w]+)\s+=\s+(\w+)\s*($|,.+$)/ ) {
            $line = "$1 = INHERIT" . ( $3 ? $3 : '' );
        }
        elsif ( $line =~ /^(log4perl\.logger\.[\.\w]+)\s+=\s+(\w+)\s*($|,.+$)/ ) {
            $line = "$1 = $level" . ( $3 ? $3 : '' );
        }
        $logger_cnf .= "$line\n";
    }
    close F;

    return (0, undef) unless length($logger_cnf);

    open F, ">$log_filename" or return (0, undef);
    print F $logger_cnf;
    close F;

    return (1, '');
}

sub set_debug_all {
    my $cli    = shift;
    my $params = shift || {};

    if ( !exists( $params->{level} ) ) {
        $cli->error("invalid or empty parameter 'level'");
        return (0, undef);
    }

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my $level = $params->{level};
    if ( !defined($level) ) {
        $cli->error( 'invalid parameter level=' . $params->{level} );
        return (0, undef);
    }

    # load current list of local dicom devices
    my ($local_devices, $cond) = $config->get_table('aeLocalTable');
    $cli->warn("failed to load local dicom devices: $cond") unless $local_devices;
    if ( defined($local_devices) && scalar( @{$local_devices} ) ) {
        foreach my $entry ( @{$local_devices} ) {
            my ( $key, $rec ) = ( $entry->{id}, $entry->{value} );

            if ( $rec->{'log-level'} ne 'default' ) {

                # set log level to default (-1)
                $config->set_record( 'aeLocalTable', $key, { 'log-level' => 'default' } );
            }
        }
    }

    # load current list of remote dicom devices
    my $remote_devices;
    ($remote_devices, $cond) = $config->get_table('aeRemoteTable');
    $cli->warn("failed to load remote dicom devices: $cond") unless $remote_devices;
    if ( defined($remote_devices) && scalar( @{$remote_devices} ) ) {
        foreach my $entry ( @${remote_devices} ) {
            my ( $key, $rec ) = ( $entry->{id}, $entry->{value} );

            if ( $rec->{'log-level'} ne 'default' ) {

                # set log level to default (-1)
                $config->set_record( 'aeRemoteTable', $key, { 'log-level' => 'default' } );
            }
        }
    }

    $config->set_scalar( 'logSystem', $level );
    setlog4( $params->{level} );

    return (1, '');
}

sub info_debug_all {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my $output = '';

    # print base log triggers
    foreach my $n ( keys( %{$root_log_nodes} ) ) {
        foreach my $m ( @{ $root_log_nodes->{$n} } ) {
            my $tag = $m;
            my ($v, $cond)   = $config->get_scalar($tag);
            $output .= "$m: ";
            if ( defined($v) ) {
                $output .= "$v\n";
            }
            else {
                $cli->warn("failed to get $tag from configuration: $cond");
            }
        }
    }

    # print inherited (depends on base) log triggers

    # load current list of local dicom devices
    my ($local_devices, $cond) = $config->get_table('aeLocalTable');

    $cli->warn("failed to load local dicom devices: $cond") unless $local_devices;
    if ( defined($local_devices) && scalar( @{$local_devices} ) ) {
        $output .= "\nLocal DICOM Devices:\n";
        foreach my $entry ( @${local_devices} ) {
            my ( $key, $rec ) = ( $entry->{id}, $entry->{value} );

            if ( $rec->{'log-level'} ne 'default' ) {
                $output .= '    id ' . $key . ' log-level = ' . $rec->{'log-level'} . "\n";
            }
        }
    }

    # load current list of remote dicom devices
    my $remote_devices;
    ($remote_devices, $cond) = $config->get_table('aeRemoteTable');
    $cli->warn("failed to load remote dicom devices: $cond") unless $remote_devices;
    if ( defined($remote_devices) && scalar( @{$remote_devices} ) ) {
        $output .= "\nRemote DICOM Devices:\n";
        foreach my $entry ( @${remote_devices} ) {
            my ( $key, $rec ) = ( $entry->{id}, $entry->{value} );

            if ( $rec->{'log-level'} ne 'default' ) {
                $output .= '    index ' . $key . ' log-level = ' . $rec->{'log-level'} . "\n";
            }
        }
    }

    # calculate files and sizes
    my ( $log_num, $log_size, $other_num, $other_size ) = ( 0, 0, 0, 0 );
    find(
        {
            wanted => sub {
                if   (/\.log$/) { $log_num++;   $log_size   += -s }
                else            { $other_num++; $other_size += -s }
            }
        },
        SOMI::Const::LOG_PATH
    );

    $output .= "\n$log_num log files ("
      . SOMI::Utils::Units::formatSize($log_size)
      . "), $other_num other files ("
      . SOMI::Utils::Units::formatSize($other_size)
      . "), totally "
      . SOMI::Utils::Units::formatSize( $log_size + $other_size ) . "\n";

    return (1, $output);
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Log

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
