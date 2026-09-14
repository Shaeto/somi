package SOMI::Dicom::Device;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Untaint;
use SOMI::Const::TLS;
use SOMI::Dicom::UID;
use SOMI::Dicom::DcmFile;
use SOMI::Utils::Execute;
use SOMI::Dicom::Network::SCU;
use SOMI::Utils::Path qw(remove_tree);

use File::Path qw(make_path);

#### Class Methods ####

sub new {
    my $class  = shift;
    my $params = shift || {};    # hash of dicom device network params

    my $self = { _params => $params };

    bless $self, $class;
    return $self;
}

sub from_record {
    my $class = shift;

    my $self = { _params => { ae => '', host => '', port => 0 } };

    bless $self, $class;
    return $self;
}

sub ae {
    my $self = shift;

    return $self->{_params}->{ae};
}

sub host {
    my $self = shift;

    return $self->{_params}->{host};
}

sub port {
    my $self = shift;

    return $self->{_params}->{port};
}

sub url {
    my $self = shift;

    my $url_ = ( $self->tls ? 'dicoms' : 'dicom' ) . '://';

    if ( '*' eq $self->host ) {
        $url_ .= 'localhost';
    }
    else {
        $url_ .= $self->host;
    }

    my $port = $self->port;
    if ( defined($port) && $port ) {
        $url_ .= ":$port";
    }

    my $ae = $self->ae;
    if ( defined($ae) && length($ae) ) {
        $url_ .= "/$ae";
    }

    return $url_;
}

sub max_pdu {
    my $self = shift;

    return $self->{_params}->{max_pdu} || 131072;
}

sub mode {
    my $self = shift;

    return $self->{_params}->{mode} || 'unsecure';
}

sub tls {
    my $self = shift;

    return $self->mode eq 'secure';
}

sub peer_auth {
    my $self = shift;

    return $self->{_params}->{peer_auth} || 'require';
}

sub cert {
    my $self = shift;

    return $self->{_params}->{cert} || '';
}

sub private_key {
    my $self = shift;

    return $self->{_params}->{private_key} || '';
}

sub certs_other {
    my $self = shift;

    return $self->{_params}->{certs_other} || undef;
}

sub tls_profile {
    my $self = shift;

    return $self->{_params}->{tls_profile} || '';
}

sub cipher {
    my $self = shift;

    return $self->{_params}->{cipher} || '';
}

sub dhparam {
    my $self = shift;

    return $self->{_params}->{dhparam} || '';
}

sub timeout {
    my $self = shift;

    return 30;
}

sub storage {
    my $self = shift;

    return $self->{_params}->{storage};
}

sub enabled {
    my $self = shift;

    return 0;
}

sub make_cmdline_network_opts {
    my $self = shift;

    my @opts = ( '-aec', SOMI::Untaint::untaint_param( $self->ae ) );

    if ( $self->tls ) {
        my $cert = $self->cert;
        my $pkey = $self->private_key;

        if ( $cert && $pkey ) {
            push @opts, ( '+tls', SOMI::Untaint::untaint_param($pkey), SOMI::Untaint::untaint_param($cert) );
        }
        else {
            # anonymous tls ?
            push @opts, '+tla';
        }

        my $certs_other = $self->certs_other;

        if ( ref($certs_other) eq 'ARRAY' ) {
            for my $cert_other ( @{$certs_other} ) {
                push @opts, ( '+cf', SOMI::Untaint::untaint_param($cert_other) );
            }
        }
        elsif ( defined($certs_other) && length($certs_other) ) {
            push @opts, ( '+cf', SOMI::Untaint::untaint_param($certs_other) );
        }

        my $peer_auth = $self->peer_auth;

        if ( $peer_auth eq 'ignore' ) {
            push @opts, '-ic';
        }
        elsif ( $peer_auth eq 'verify' ) {
            push @opts, '-vc';
        }
        else {
            push @opts, '-rc';
        }

        my $cipher = $self->cipher;
        if ($cipher) {
            push @opts, ( '+cs', SOMI::Untaint::untaint_param($cipher) );
        }

        my $dhparam = $self->dhparam;
        if ($dhparam) {
            push @opts, ( '+dp', SOMI::Untaint::untaint_param($dhparam) );
        }

        my $tls_profile = SOMI::Const::TLS::get_dcmtk_tls_profile_cmdline( $self->tls_profile );
        if ($tls_profile) {
            push @opts, $tls_profile;
        }
    }

    push @opts, ( SOMI::Untaint::untaint_param( $self->host ), SOMI::Untaint::untaint_param( $self->port ) );

    return @opts;
}

# does dicom c-find request to the selected device
# returns ref to array of result dicoms (SOMI::Dicom::DcmFile) or undef if failed
# if failed please check object warn and error methods
sub cfind {
    my $self   = shift;
    my $aet    = shift;    # my application entity title
    my $ds     = shift;    # SOMI::Dicom::Dataset
    my $root   = shift || 'STUDY';
    my $limit  = shift || 0;
    my $params = shift || {};

    $self->error('');
    $self->warn('');
    $self->info('');
    $self->command('');

    if ( !defined $ds ) {
        $self->error('Dataset is not defined');
        return undef;
    }

    $root = $ds->getValueDef( '', 'QueryRetrieveLevel' )
      unless defined($root) && length($root);

    my @r;

    my $fast_find = $self->tls == 0;

    if ($fast_find) {
        my $find_class_uid;
        if ( $root eq 'STUDY' ) {
            $find_class_uid = SOMI::Dicom::UID::UID_FINDStudyRootQueryRetrieveInformationModel;
        }
        elsif ( $root eq 'PATIENT' ) {
            $find_class_uid = SOMI::Dicom::UID::UID_FINDPatientRootQueryRetrieveInformationModel;
        }
        elsif ( $root eq 'WORKLIST' ) {
            $find_class_uid = SOMI::Dicom::UID::UID_FINDModalityWorklistInformationModel;
        }
        else {
            $self->error("Root of the Informational Model is not correct [$root]");
            return undef;
        }

        my ( $callingAddress, $calledAddress ) = ( "dicom:///$aet", $self->url );

        my $scu = SOMI::Dicom::Network::SCU->new();
        if ( defined($scu) ) {

            my ( $res, $code, $msg ) =
              $scu->open( $callingAddress, $calledAddress, ( $self->timeout || 30 ), ( $self->max_pdu || 131072 ) );
            if ($res) {
                ( $res, $code, $msg ) = $scu->createAssociation;
                if ($res) {
                    ( $res, $code, $msg ) = $scu->addPresentationContext(
                        $find_class_uid,
                        [
                            SOMI::Dicom::UID::UID_LittleEndianExplicitTransferSyntax,
                            SOMI::Dicom::UID::UID_LittleEndianImplicitTransferSyntax
                        ]
                    );

                    if ($res) {
                        ( $res, $code, $msg ) = $scu->requestAssociation;
                        if ($res) {
                            ( $res, $code, $msg ) = $scu->find( $root, $ds, \@r );
                            if ($res) {
                            }
                            else {
                                $self->error(
"failed to send c-find ($find_class_uid) request $callingAddress\->$calledAddress, [$code, $msg]"
                                );
                            }
                        }
                        else {
                            $self->error("failed to request association $callingAddress\->$calledAddress, [$code, $msg]");
                        }
                    }
                    else {
                        $self->error(
"failed to create presentation context $find_class_uid for $callingAddress\->$calledAddress, [$code, $msg]"
                        );
                    }
                }
                else {
                    $self->error( "failed to create association $callingAddress\->" . $calledAddress . ", [$code, $msg]" );
                }
            }
            else {
                $self->error("failed to initialize network structures $callingAddress\->$calledAddress, [$code, $msg]");
            }
        }
        else {
            $self->error("failed to create scu object $callingAddress\->$calledAddress");
        }

        $scu = undef;

        if ( scalar(@r) == 0 && length( $self->error() ) ) {
            return undef;
        }
    }
    else {
        my $tmpworkdir        = SOMI::Const::TMP_PATH . '/cfind.' . $$ . time . rand(32768);
        my $query_result_path = $tmpworkdir . '/results';
        my $query_dcm_file    = $tmpworkdir . '/query.dcm';

        my @cmd = ( '/usr/bin/findscu', '-ll', 'info' );

        my ( $max_pdu, $timeout );
        if ( exists( $params->{timeout} ) ) {
            $timeout = $params->{timeout};
        }
        $timeout = $self->timeout unless $timeout;
        if ($timeout) {
            push @cmd, ( '-to', $timeout );
        }
        if ( exists( $params->{max_pdu} ) ) {
            $max_pdu = $params->{max_pdu};
        }
        $max_pdu = $self->max_pdu unless $max_pdu;
        if ($max_pdu) {
            push @cmd, ( '-pdu', $max_pdu );
        }

        #    $cmd .= ' -lc "' . SOMI::Const::LOG_CONFIG . '"';

        push @cmd, ( '-od', $query_result_path, '-sr', '-X' );

        if ( $root eq 'STUDY' ) {
            push @cmd, '-S';
        }
        elsif ( $root eq 'PATIENT' ) {
            push @cmd, '-P';
        }
        elsif ( $root eq 'WORKLIST' ) {
            push @cmd, '-W';
        }

        push @cmd, ( '--cancel', $limit + 5 ) if defined($limit) && $limit;

        push @cmd, ( '-aet', $aet, $self->make_cmdline_network_opts, $query_dcm_file );

        # save command for history
        $self->command( join( ' ', @cmd ) );

        make_path($query_result_path);
        $ds->save($query_dcm_file);

        my ( $cmd_res, $cmd_stdout, $cmd_stderr ) = SOMI::Utils::Execute::run( \@cmd );

        if ( $cmd_res != 0 ) {
            if ($cmd_stdout) {
                $self->info($cmd_stdout);
            }

            if ($cmd_stderr) {
                $self->error($cmd_stderr);
            }
            else {
                $self->error( 'Failed to execute ' . join( ' ', @cmd ) );
            }

            remove_tree($tmpworkdir);

            return undef;
        }

        my @rsp_names;

        if ( opendir( my $dh, $query_result_path ) ) {
            while ( my $name = readdir $dh ) {
                next if $name eq "." or $name eq "..";
                push @rsp_names, $name;
            }
            closedir $dh;
        }

        if ( scalar @rsp_names ) {
            @rsp_names = sort(@rsp_names);
            for my $name (@rsp_names) {
                my $d = SOMI::Dicom::DcmFile->new( "$query_result_path/$name", 'UTF-8' );
                push( @r, $d ) if ( $d && $d->is_ok );
            }
        }

        $self->error($cmd_stderr) if $cmd_stderr;
        $self->info($cmd_stdout)  if $cmd_stdout;

        remove_tree($tmpworkdir);

        if ( $cmd_stderr && scalar(@r) == 0 ) {
            return undef;
        }
    }

    return \@r;
}

# do C-STORE
sub cstore {
    my $self     = shift;
    my $aet      = shift;         # my application entity title
    my $dcm_file = shift;
    my $params   = shift || {};

    $self->error('');
    $self->warn('');
    $self->info('');
    $self->command('');

    if ( !defined $dcm_file ) {
        $self->error('File parameter is empty');
        return 0;
    }

    if ( !-e $dcm_file ) {
        $self->error( 'File ' . $dcm_file . ' is not exist' );
        return 0;
    }

    my @cmd = ('/usr/bin/dcmsend');

    #    $cmd .= ' -v';
    push @cmd, ( '-ll', 'info' );

    my ( $max_pdu, $timeout );
    if ( exists( $params->{timeout} ) ) {
        $timeout = $params->{timeout};
    }
    $timeout = $self->timeout unless $timeout;
    if ($timeout) {
        push @cmd, ( '-to', $timeout );
    }
    if ( exists( $params->{max_pdu} ) ) {
        $max_pdu = $params->{max_pdu};
    }
    $max_pdu = $self->max_pdu unless $max_pdu;
    if ($max_pdu) {
        push @cmd, ( '-pdu', $max_pdu );
    }

    #    $cmd .= ' -lc "' . SOMI::Const::LOG_CONFIG . '"';

    push @cmd, ( '-dn', '-nuc' );

    push @cmd, ( '-aet', $aet, $self->make_cmdline_network_opts, $dcm_file );

    # save command for history
    $self->command( join( ' ', @cmd ) );

    my $tmpworkdir = SOMI::Const::TMP_PATH . '/store.' . $$ . time . rand(32768);

    make_path($tmpworkdir);

    my ( $cmd_res, $cmd_stdout, $cmd_stderr ) = SOMI::Utils::Execute::run( \@cmd );

    if ( $cmd_res != 0 ) {
        if ($cmd_stdout) {
            $self->info($cmd_stdout);
        }

        if ($cmd_stderr) {
            $self->error($cmd_stderr);
        }
        else {
            $self->error( 'Failed to execute ' . join( ' ', @cmd ) );
        }

        remove_tree($tmpworkdir);
        return 0;
    }

    $self->error($cmd_stderr) if $cmd_stderr;
    $self->info($cmd_stdout)  if $cmd_stdout;

    remove_tree($tmpworkdir);

    if ($cmd_stderr) {
        return 0;
    }

    return 1;
}

# does dicom c-move request to the selected device
# returns ref to array of result dicoms (SOMI::Dicom::DcmFile) or undef if failed
# if failed please check object warn and error methods
sub cmove {
    my $self   = shift;
    my $aet    = shift;    # my application entity title
    my $aem    = shift;    # c-move destination application entity title
    my $ds     = shift;    # SOMI::Dicom::Dataset
    my $root   = shift || 'STUDY';
    my $params = shift || {};

    $self->error('');
    $self->warn('');
    $self->info('');
    $self->command('');

    if ( !defined $ds ) {
        $self->error('Dataset is not defined');
        return undef;
    }

    $root = $ds->getValueDef( '', 'QueryRetrieveLevel' )
      unless defined($root) && length($root);

    my $tmpworkdir       = SOMI::Const::TMP_PATH . '/cmove.' . $$ . time . rand(32768);
    my $move_result_path = $tmpworkdir . '/results';
    my $move_dcm_file    = $tmpworkdir . '/move.dcm';

    my @cmd = ('/usr/bin/movescu');

    #    $cmd .= ' -v';
    push @cmd, ( '-ll', 'info' );

    my ( $max_pdu, $timeout );
    if ( exists( $params->{timeout} ) ) {
        $timeout = $params->{timeout};
    }
    $timeout = $self->timeout unless $timeout;
    if ($timeout) {
        push @cmd, ( '-to', $timeout );
    }
    if ( exists( $params->{max_pdu} ) ) {
        $max_pdu = $params->{max_pdu};
    }
    $max_pdu = $self->max_pdu unless $max_pdu;
    if ($max_pdu) {
        push @cmd, ( '-pdu', $max_pdu );
    }

    #    $cmd .= ' -lc "' . SOMI::Const::LOG_CONFIG . '"';

    if ( $root eq 'STUDY' ) {
        push @cmd, '-S';
    }
    elsif ( $root eq 'PATIENT' ) {
        push @cmd, '-P';
    }
    elsif ( $root eq 'WORKLIST' ) {
        push @cmd, '-W';
    }

    push @cmd, ( '-aet', $aet );

    if ( defined($aem) && length($aem) ) {
        push @cmd, ( '-aem', $aem );
    }
    else {
        push @cmd, ( '-aem', $aet );
    }

    push @cmd, ( $self->make_cmdline_network_opts, $move_dcm_file );

    # save command for history
    $self->command( join( ' ', @cmd ) );

    make_path($move_result_path);
    $ds->save($move_dcm_file);

    my ( $cmd_res, $cmd_stdout, $cmd_stderr ) = SOMI::Utils::Execute::run( \@cmd );
    if ( $cmd_res != 0 ) {
        if ($cmd_stdout) {
            $self->info($cmd_stdout);
        }

        if ($cmd_stderr) {
            $self->error($cmd_stderr);
        }
        else {
            $self->error( 'Failed to execute ' . join( ' ', @cmd ) );
        }

        remove_tree($tmpworkdir);

        return 0;
    }

    my $error_msg;
    my $warn_msg;
    my $info_msg = '';

    if ( defined($cmd_stderr) ) {
        my ( $str_errors, $str_warnings );
        foreach ( split /^/, $cmd_stderr ) {
            chomp;

            if ( $_ =~ /^E:\s+(.+)$/ ) {
                $error_msg .= ', ' if length $error_msg;
                $error_msg .= $_;
            }

            if ( $_ =~ /^W:\s+(.+)$/ ) {
                $warn_msg .= ', ' if length $warn_msg;
                $warn_msg .= $_;
            }
            $info_msg .= $_ . "\n";
        }
    }
    $info_msg .= $cmd_stdout if $cmd_stdout;

    $self->error($error_msg) if $error_msg;
    $self->warn($warn_msg)   if $warn_msg;
    $self->info($info_msg)   if $info_msg;

    remove_tree($tmpworkdir);

    if ( length($error_msg) ) {
        return 0;
    }

    return 1;
}

# does dicom c-echo request to the selected device
# returns 1 if successful or 0/undef if failed
# if failed please check object info, warn and error methods
sub cecho {
    my $self   = shift;
    my $aet    = shift;         # my application entity title
    my $params = shift || {};

    $self->error('');
    $self->warn('');
    $self->info('');
    $self->command('');

    my $tmpworkdir = SOMI::Const::TMP_PATH . '/cecho.' . $$ . time . rand(32768);

    my @cmd = ('/usr/bin/echoscu');

    if ( exists( $params->{ll} ) ) {
        push @cmd, ( '-ll', $params->{ll} );
    }
    else {
        push @cmd, ( '-ll', 'info' );
    }

    my ( $max_pdu, $timeout );
    if ( exists( $params->{timeout} ) ) {
        $timeout = $params->{timeout};
    }
    $timeout = $self->timeout unless $timeout;
    if ($timeout) {
        push @cmd, ( '-to', $timeout );
    }
    if ( exists( $params->{max_pdu} ) ) {
        $max_pdu = $params->{max_pdu};
    }
    $max_pdu = $self->max_pdu unless $max_pdu;
    if ($max_pdu) {
        push @cmd, ( '-pdu', $max_pdu );
    }

    push @cmd, ( '-aet', $aet, $self->make_cmdline_network_opts );

    # save command for history
    $self->command( join( ' ', @cmd ) );

    make_path($tmpworkdir);

    my ( $cmd_res, $cmd_stdout, $cmd_stderr ) = SOMI::Utils::Execute::run( \@cmd );

    if ( $cmd_res != 0 ) {
        if ($cmd_stdout) {
            $self->info($cmd_stdout);
        }

        if ($cmd_stderr) {
            $self->error($cmd_stderr);
        }
        else {
            $self->error( 'Failed to execute ' . join( ' ', @cmd ) );
        }

        remove_tree($tmpworkdir);

        return undef;
    }

    $self->error($cmd_stderr) if $cmd_stderr;
    $self->info($cmd_stdout)  if $cmd_stdout;

    remove_tree($tmpworkdir);

    if ($cmd_stderr) {
        return undef;
    }

    return 1;
}

# get or set error message
sub error {
    my $self = shift;
    my $msg  = shift;

    if ( !defined $msg ) {
        return $self->{_error_msg}
          if exists $self->{_error_msg}
          && defined $self->{_error_msg};
        return '';
    }
    $self->{_error_msg} = $msg;

    $self;
}

# get or set warning message
sub warn {
    my $self = shift;
    my $msg  = shift;

    if ( !defined $msg ) {
        return $self->{_warn_msg}
          if exists $self->{_warn_msg}
          && defined $self->{_warn_msg};
        return '';
    }
    $self->{_warn_msg} = $msg;

    $self;
}

sub info {
    my $self = shift;
    my $msg  = shift;

    if ( !defined $msg ) {
        return $self->{_info_msg}
          if exists $self->{_info_msg}
          && defined $self->{_info_msg};
        return '';
    }
    $self->{_info_msg} = $msg;

    $self;
}

sub command {
    my $self = shift;
    my $cmd  = shift;

    if ( !defined $cmd ) {
        return $self->{_command}
          if exists $self->{_command}
          && defined $self->{_command};
        return '';
    }
    $self->{_command} = $cmd;

    $self;
}

1;
__END__

=head1 NAME
SOMI::Dicom::Device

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
