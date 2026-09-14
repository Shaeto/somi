package SOMI::Statistics::Network;

use strict;
use warnings;

use Try::Tiny;
use RRD::Simple;
use File::Path          qw(make_path);
use SOMI::Utils::Path qw(remove_tree);
use SOMI::Model::Router;
use SOMI::Const;

use constant DCMNET_RRD => SOMI::Const::STAT_PATH . '/dcmnet.rrd';

sub new {
    my $class = shift;

    # allow to create rrd database
    my $can_create = shift || 0;

    my $rrd;

    try {
        $rrd = RRD::Simple->new( file => DCMNET_RRD );
        if ( !-f DCMNET_RRD && $can_create ) {
            make_path( SOMI::Const::STAT_PATH, { owner => 'somi', group => 'somi' } ) if !-d SOMI::Const::STAT_PATH;

            $rrd->create( in => 'COUNTER', out => 'COUNTER' );
        }
    }
    catch {
    };

    return undef unless defined($rrd);

    my $self = { _rrd => $rrd };
    bless $self, $class;

    return $self;
}

sub update {
    my $self = shift;

    return 0 unless $self->{_rrd};

    my $somi = SOMI::Model::Router->new;
    return 0 unless $somi;

    my $config = $somi->config;
    return 0 unless defined($config);

    my $in  = $config->get_scalar('aeBytesReceived');
    my $out = $config->get_scalar('aeBytesSent');

    return 0 unless defined($in) && defined($out);

    $self->{_rrd}->update( time(), in => "$in", out => "$out" );

    my @cmd = ();

    if ( $RRD::Simple::VERSION < 1.44 ) {
        push @cmd, ( "DEF:in=" . DCMNET_RRD . ":in:AVERAGE"   => "" );
        push @cmd, ( "DEF:out=" . DCMNET_RRD . ":out:AVERAGE" => "" );
    }

    push @cmd,
      (
        title                                               => "DICOM Net Utilization",
        destination                                         => SOMI::Const::STAT_PATH,
        width                                               => 600,
        color                                               => [ "BACK#fff", "SHADEA#fff", "SHADEB#fff" ],
        "CDEF:out_neg=out,-1,*"                             => "",
        "AREA:in#32CD32:In"                                 => "",
        "LINE1:in#336600"                                   => "",
        "GPRINT:in:MAX: Max\\: %5.1lf %s"                   => "",
        "GPRINT:in:AVERAGE: Avg\\: %5.1lf %S"               => "",
        "GPRINT:in:LAST: Current\\: %5.1lf %Sbytes/sec\\n"  => "",
        "AREA:out_neg#4169E1:Out"                           => "",
        "LINE1:out_neg#0033CC"                              => "",
        "GPRINT:out:MAX: Max\\: %5.1lf %s"                  => "",
        "GPRINT:out:AVERAGE: Avg\\: %5.1lf %S"              => "",
        "GPRINT:out:LAST: Current\\: %5.1lf %Sbytes/sec\\n" => "",
        "HRULE:0#000000"                                    => "",
        sources                                             => []
      );

    $self->{_rrd}->graph(@cmd);

    return 1;
}

sub graph_file {
    my $period = shift || 'daily';

    my $file_name = SOMI::Const::STAT_PATH . '/dcmnet-';

    if ( $period eq 'annual' ) {
        $file_name .= 'annual';
    }
    elsif ( $period eq 'monthly' ) {
        $file_name .= 'monthly';
    }
    elsif ( $period eq 'weekly' ) {
        $file_name .= 'weekly';
    }
    elsif ( $period eq 'daily' ) {
        $file_name .= 'daily';
    }
    $file_name .= '.png';

    return $file_name;
}

sub is_graph_exists {
    my $period = shift || 'daily';

    my $file_name = graph_file($period);

    return 0 unless -f $file_name;

    return 1;
}

sub graph {
    my $self   = shift;
    my $period = shift || 'daily';

    my $file_name = graph_file($period);

    return undef unless -f $file_name;

    open( FH, "<", $file_name ) or return undef;
    binmode(FH);

    my $buffer;
    my $stat_data = "";

    while ( read( FH, $buffer, 16384 ) > 0 ) {
        $stat_data .= $buffer;
    }
    close(FH);

    return $stat_data;
}

1;
__END__

=head1 NAME
SOMI::Statistics::Network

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
