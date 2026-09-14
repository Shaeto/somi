package SOMI::Logs::Files;

use strict;
use warnings;

use SOMI::Const;
use File::stat qw();
use POSIX      qw(mktime);
use SOMI::Logs::Parser;

my %LOGGING_ZONES = (
    'cid' => {
        'modules' => [ "dcmnet", "hl7net" ]
    },
    'dicom_cid' => {
        'modules' => ["dcmnet"]
    },
    'hl7_cid' => {
        'modules' => ["hl7net"]
    },
    'access' => {
        'modules' => [ "dicom_access", "hl7_access" ]
    },
    'dicom_access' => {
        'modules' => ["dicom_access"]
    },
    'hl7_access' => {
        'modules' => ["hl7_access"]
    },
    'dicom' => {
        'modules' => [
            "dcmnet",            "acl",       "ae_manager",   "cerr",         "cout",          "data_processor",
            "dcmlua",            "somi",    "destinations", "dicom_access", "dicom_handler", "dicom_monitor",
            "dicom_mon_manager", "dicom_scp", "dicom_scu",    "filters",      "local_ae",      "priors",
            "proxies",           "queue",     "routes",       "rules",        "storages",      "studies_recv",
            "studies_sent",      "vna"
        ]
    },
    'hl7' => {
        'modules' => [ "hl7net", "hl7_access", "hl7_handler", "hl7", "hl7router", "hl7_scp", "hl7workflow" ]
    },
    '_no_level_' => {
        'modules' => [ "dcmnet", "hl7net", "dicom_access", "hl7_access", "studies_recv", "studies_sent" ]
    }
);

sub new {
    my $class  = shift;
    my $params = shift || {};

    my $self = { _params => $params, parser => SOMI::Logs::Parser->new() };

    bless $self, $class;
    return $self;
}

sub parser {
    my $self = shift;

    return $self->{parser};
}

sub params {
    my $self  = shift;
    my $name  = shift;
    my $value = shift;

    return $self->{_params} unless defined($name) && length($name);

    if ( defined($value) ) {
        $self->{_params}->{$name} = $value;
        return $self;
    }

    return undef unless ( exists( $self->{_params}->{$name} ) && length( $self->{_params}->{$name} ) );

    return $self->{_params}->{$name};
}

sub req_cid {
    my $self = shift;

    return $self->params('cid');
}

sub req_dir {
    my $self = shift;

    my $v = $self->params('dir');

    return undef unless defined($v) && length($v);

    $v = uc($v);

    return 0 if $v eq 'IN';
    return 1 if $v eq 'OUT';

    return '*';
}

sub req_lvl {
    my $self = shift;

    my $v = $self->params('lvl');
    $v = $self->params('level') unless defined($v);

    return undef unless defined($v) && length($v);

    $v = uc( substr( $v, 0, 3 ) );

    return 1 if $v eq 'AUD';
    return 3 if $v eq 'ERR';
    return 4 if $v eq 'WAR';
    return 5 if $v eq 'NOT';
    return 6 if $v eq 'INF';
    return 7 if $v eq 'DEB';

    return '*';
}

sub req_limit {
    my $self = shift;

    return $self->params('limit');
}

sub req_start_time {
    my $self  = shift;
    my $value = shift;

    return $self->params( 'start_time', $value );
}

sub req_end_time {
    my $self  = shift;
    my $value = shift;

    return $self->params( 'end_time', $value );
}

sub req_text {
    my $self = shift;

    return $self->params('text');
}

sub req_reverse {
    my $self = shift;
    my $v    = uc( $self->params('direction') || '' );
    return $v eq 'BACKWARD';
}

sub req_case_sens_match {
    my $self = shift;

    return $self->params('case_sens_match');
}

sub req_string_time {
    my $self = shift;

    return $self->params('str_time');
}

sub _extract_dir {
    my $self  = shift;
    my $s_ref = $_[0];

    my ( $dir, $dir_pos, $dir_len ) = $self->parser->ParseDIR($s_ref);

    return $dir;
}

sub _extract_cid {
    my $self  = shift;
    my $s_ref = $_[0];

    my ( $cid, $cid_pos, $cid_len ) = $self->parser->ParseCID($s_ref);

    return $cid;
}

# parse and return log line timespamp (unix epoch time in milliseconds)
sub _extract_datetime {
    my $self  = shift;
    my $s_ref = $_[0];

    my ( $ts, $dpos, $dlen ) = $self->parser->ParseTimestamp($s_ref);

    return $ts;
}

sub _read {
    my $self        = shift;
    my $log_name    = shift;
    my $read_params = shift || {};

    my %data;

    my (
        $req_start_time, $req_end_time,        $req_cid,   $req_dir,     $req_lvl,
        $req_text,       $req_case_sens_match, $req_limit, $req_reverse, $req_str_time
    );

    $req_cid             = $self->req_cid;
    $req_dir             = $self->req_dir;
    $req_lvl             = $self->req_lvl;
    $req_start_time      = $self->req_start_time;
    $req_end_time        = $self->req_end_time;
    $req_text            = $self->req_text;
    $req_case_sens_match = $self->req_case_sens_match;
    $req_limit           = $self->req_limit || -1;
    $req_reverse         = $self->req_reverse;
    $req_str_time        = $self->req_string_time;

    my $params = {};

    $params->{start_time} = $req_start_time if defined($req_start_time);
    $params->{end_time}   = $req_end_time   if defined($req_end_time);
    $params->{cid}        = $req_cid        if defined($req_cid);
    $params->{dir}        = $req_dir        if defined($req_dir);
    $params->{lvl}        = $req_lvl        if defined($req_lvl);
    $params->{text}       = $req_text       if defined($req_text);
    $params->{limit}      = $req_limit      if defined($req_limit);
    $params->{backward}   = $req_reverse    if defined($req_reverse);
    $params->{str_time}   = $req_str_time   if defined($req_str_time);

    foreach ( @{ $LOGGING_ZONES{'_no_level_'}->{'modules'} } ) {
        if ( $log_name eq $_ ) {
            $params->{dir} = '*' unless exists( $params->{dir} );
            delete( $params->{lvl} ) if exists( $params->{lvl} );
            last;
        }
    }

    $params->{on_message} = $self->on('message');

    my $log_file_name = SOMI::Const::LOG_PATH . '/' . $log_name . '.log';

    my $parse_params;

    if ( ref($read_params) eq 'HASH' ) {
        $parse_params = { %{$params}, %{$read_params} };
    }
    else {
        $parse_params = $params;
    }

    #    if ( $req_reverse ) {
    #        $self->parser->ParseFileReverse( $log_file_name, $parse_params, \%data );
    #    }
    #    else {
    $self->parser->ParseFile( $log_file_name, $parse_params, \%data );

    #    }

    return \%data;
}

# return ref to array of log records (time, cid, log name, log record)
sub messages {
    my $self         = shift;
    my $local_params = shift || {};

    my $params = $self->params;

    my $logs    = {};
    my $modules = {};
    my $min_limit_exceed_time;

    my $req_zones = $params->{zone} || $local_params->{zone};
    if ( defined($req_zones) ) {
        foreach my $zone ( split( /,/, $req_zones ) ) {
            if ( exists( $LOGGING_ZONES{$zone} ) ) {
                foreach ( @{ $LOGGING_ZONES{$zone}->{'modules'} } ) {
                    $modules->{$_} = 1;
                }
            }
        }
    }

    my $req_modules = $params->{module} || $local_params->{module};
    if ( defined($req_modules) ) {
        foreach ( split( /,/, $req_modules ) ) {
            $modules->{$_} = 1;
        }
    }

    if ( !defined($req_zones) && !defined($req_modules) ) {
        foreach ( @{ $self->modules() } ) {
            $modules->{ $_->{name} } = 1;
        }
    }

    # try to get CID start time to limit and optimise search
    if ( $self->req_cid() && !defined( $self->req_start_time ) && !defined( $self->req_end_time ) ) {
        my $min_t;
        foreach my $l ( @{ $LOGGING_ZONES{'cid'}->{'modules'} } ) {
            if ( exists( $modules->{$l} ) ) {
                my $e = $self->_read( $l, $local_params );
                if ( defined($e) ) {
                    my $a = $e->{data};
                    if ( defined($a) && scalar( @{$a} ) ) {
                        $logs->{$l} = $a;
                        $min_t = $a->[0]->{t};
                        for ( my $i = 1 ; $i < scalar( @{$a} ) ; $i++ ) {
                            $min_t = $a->[$i]->{t}
                              if ( exists( $a->[$i]->{t} ) && length( $a->[$i]->{t} ) && $a->[$i]->{t} < $min_t );
                        }
                    }
                    my $limit_exceed_time = $e->{limit_exceed_time};
                    if ($limit_exceed_time) {
                        if ( $self->req_reverse() ) {
                            if ( !defined($min_limit_exceed_time) || $limit_exceed_time > $min_limit_exceed_time ) {
                                $min_limit_exceed_time = $limit_exceed_time;
                            }
                        }
                        else {
                            if ( !defined($min_limit_exceed_time) || $limit_exceed_time < $min_limit_exceed_time ) {
                                $min_limit_exceed_time = $limit_exceed_time;
                            }
                        }
                    }
                }
                delete $modules->{$l};
            }
        }
        if ( defined($min_t) ) {
            $self->req_start_time($min_t);
        }
    }

    my $result = { value => $logs };

    foreach my $l ( keys( %{$modules} ) ) {
        my $e = $self->_read( $l, $local_params );
        if ( defined($e) ) {
            my $a = $e->{data};
            if ( defined($a) && scalar( @{$a} ) ) {
                $logs->{$l} = $a;
                my $limit_exceed_time = $e->{limit_exceed_time};
                if ($limit_exceed_time) {
                    if ( $self->req_reverse() ) {
                        if ( !defined($min_limit_exceed_time) || $limit_exceed_time > $min_limit_exceed_time ) {
                            $min_limit_exceed_time = $limit_exceed_time;

                            # set new end time parameter to the last limit exceed time - we don't want to read useless data ?
                            $local_params->{end_time} = $min_limit_exceed_time;
                        }
                    }
                    else {
                        if ( !defined($min_limit_exceed_time) || $limit_exceed_time < $min_limit_exceed_time ) {
                            $min_limit_exceed_time = $limit_exceed_time;

                            # set new end time parameter to the last limit exceed time - we don't want to read useless data ?
                            $local_params->{end_time} = $min_limit_exceed_time;
                        }
                    }
                }
            }
        }
    }

    if ($min_limit_exceed_time) {
        $result->{limit_exceed_time} = $min_limit_exceed_time;
        foreach my $module ( keys( %{$logs} ) ) {
            my $log = $logs->{$module};
            my ( $size, $last_good_index ) = ( scalar( @{$log} ), undef );
            for ( my $i = $size - 1 ; $i >= 0 ; $i-- ) {
                if ( $self->req_reverse() ) {
                    if ( $log->[$i]->{t} >= $min_limit_exceed_time ) {
                        $last_good_index = $i;
                        last;
                    }
                }
                else {
                    if ( $log->[$i]->{t} <= $min_limit_exceed_time ) {
                        $last_good_index = $i;
                        last;
                    }
                }
            }
            if ( defined($last_good_index) ) {
                if ( $last_good_index < ( $size - 1 ) ) {
                    $#{$log} = $last_good_index;
                }
            }
            else {
                delete $logs->{$module};
            }
        }
    }

    return $result;
}

sub modules {
    my $self = shift;

    my $modules = {};
    if ( opendir( my $dh, SOMI::Const::LOG_PATH ) ) {
        while ( readdir $dh ) {
            next if $_ eq '.' || $_ eq '..';
            my $file_name = SOMI::Const::LOG_PATH . '/' . $_;
            if ( substr( $_, -4 ) eq '.log' && -f $file_name && -r $file_name ) {
                my $module_name = substr( $_, 0, -4 );
                my $fs          = { name => $module_name };
                my $sb          = File::stat::stat($file_name);
                if ( defined($sb) ) {
                    $fs->{size}              = $sb->size;
                    $fs->{mtime}             = $sb->mtime;
                    $fs->{mage}              = time - $sb->mtime;
                    $fs->{zone}              = [];
                    $modules->{$module_name} = $fs;
                }
            }
        }
        closedir $dh;
    }

    my $m = [ values %{$modules} ];

    foreach my $zone_name ( keys %LOGGING_ZONES ) {
        next if substr( $zone_name, 0, 1 ) eq '_';
        foreach ( @{ $LOGGING_ZONES{$zone_name}->{'modules'} } ) {
            if ( exists( $modules->{$_} ) ) {
                push @{ $modules->{$_}->{zone} }, $zone_name;
            }
        }
    }
    return $m;
}

1;
__END__

=head1 NAME
SOMI::Logs::Files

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
