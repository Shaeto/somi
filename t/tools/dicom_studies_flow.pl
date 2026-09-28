#!/usr/bin/perl

use strict;
use warnings;

use Getopt::Long;
use Pod::Usage;
use FindBin qw($Bin);
use Mojo::Log;

use lib "$Bin/../lib";
use SOMI::Test::Find;

use SOMI::Dicom;
use SOMI::Dicom::Network::SCU;

my $help    = 0;
my $verbose = 0;
my $host    = '';
my $port    = '';
my $aet     = '';
my $aec     = '';
my @dirs;

GetOptions(
    'help|?'   => \$help,
    'verbose+' => \$verbose,
    'aet=s'    => \$aet,
    'aec=s'    => \$aec,
    'dir=s@'   => \@dirs,
) or pod2usage(2);

pod2usage(1) if $help or scalar(@dirs) == 0;

$host = shift @ARGV if scalar(@ARGV);
$port = shift @ARGV if scalar(@ARGV);

if ( !$aet || !$aec || !$host || !$port ) {
    pod2usage(
        -verbose => 0,
        -message => "$0: отсутствует один из обязательных аргументов\n"
    );
}

my $logger = Mojo::Log->new( level => 'debug' );

print 'Ищем исследования в [' . join( ', ', @dirs ) . "]\n";
my $studies = SOMI::Test::Find->new->find_studies( \@dirs );

my @studies_uids = keys %$studies;

print "Найдено: " . scalar(@studies_uids) . " исследований\n";

my ( $opt_calling, $opt_called ) = ( "dicom:///$aet", "dicom://$host:$port/$aec" );

sub prepare_dicom {
    my $ctx = shift;
    my $dcm = shift;

    my $cur_study_uid = $dcm->getValueDef( '', 'StudyInstanceUID' );
    $ctx->{$cur_study_uid} = { 'uid' => SOMI::Dicom::newUid() } unless exists $ctx->{$cur_study_uid};
    my $study_ctx     = $ctx->{$cur_study_uid};
    my $new_study_uid = $study_ctx->{uid};

    my $cur_series_uid = $dcm->getValueDef( '', 'SeriesInstanceUID' );

    $study_ctx->{$cur_series_uid} = { 'uid' => SOMI::Dicom::newUid() } unless exists $study_ctx->{$cur_series_uid};
    my $series_ctx = $study_ctx->{$cur_series_uid};

    my $new_series_uid = $series_ctx->{uid};

    my $cur_instance_uid = $dcm->getValueDef( '', 'SOPInstanceUID' );
    $study_ctx->{$cur_instance_uid} = { 'uid' => SOMI::Dicom::newUid() } unless exists $study_ctx->{$cur_instance_uid};
    my $inst_ctx = $study_ctx->{$cur_instance_uid};

    my $new_instance_uid = $inst_ctx->{uid};

    $dcm->set( 'StudyInstanceUID',  $new_study_uid );
    $dcm->set( 'SeriesInstanceUID', $new_series_uid );
    $dcm->set( 'SOPInstanceUID',    $new_instance_uid );
}

sub send_data {
    my $ctx         = shift;
    my $dicom_files = shift;
    my ( $calling, $called, $timeout, $pdu_size ) = ( shift, shift, shift, shift );

    my ( $res, $code, $msg );

    my $total_size = 0;

    my $scu = SOMI::Dicom::Network::SCU->new();
    ( $res, $code, $msg ) = $scu->open( $calling, $called, $timeout, $pdu_size );
    if ($res) {
        ( $res, $code, $msg ) = $scu->createAssociation;
        if ($res) {
            ( $res, $code, $msg ) = $scu->addPresentationContextsFromFiles($dicom_files);
            if ($res) {
                ( $res, $code, $msg ) = $scu->requestAssociation;
                if ($res) {
                    foreach my $file_name (@$dicom_files) {

                        my $dcm = SOMI::Dicom::DcmFile->new;
                        if ( !$dcm->open($file_name) ) {
                            $logger->error("Failed to open DICOM file $file_name");
                            next;
                        }

                        prepare_dicom( $ctx, $dcm );

                        my $new_study_uid = $dcm->getValueDef( '', 'StudyInstanceUID' );

                        #			$logger->info("Sending image $file_name");
                        ( $res, $code, $msg ) = $scu->store($dcm);

                        if ( !$res ) {
                            if ( $code == 520 ) {

                                # receiver is rejected to receive this dicom (mb sop class is disabled or not supported)
                                # retry is not possible
                                $logger->error("Receiver rejected $file_name for study $new_study_uid ($code, $msg)");
                            }
                            elsif ( $code == 526 ) {

                                # DIMSE Failed to send message
                                # this code is subject to retry
                                $logger->error("DIMSE Failed to send message, $file_name for study $new_study_uid ($code, $msg)");
                            }
                            elsif ( $code == 791 ) {

                                # Peer aborted Association (or never connected)
                                # this code is subject to retry
                                $logger->error("Peer aborted Association, $file_name for study $new_study_uid ($code, $msg)");
                            }
                            else {
                                # other error, mb subject for retry
                                $logger->error("Failed to send file $file_name for study $new_study_uid ($code, $msg)");
                            }
                        }
                        else {
                            $total_size += -s $file_name;
                        }
                    }
                }
                else {
                    if ( $code == 769 ) {

                        # DUL Association Rejected
                        # NOT subject to retry
                        $logger->error("association is rejected ($calling, $called), ($code, $msg)");
                    }
                    elsif ( $code == 795 ) {

                        # Failed to establish association
                        # is subject to retry
                        $logger->error("Failed to establish association ($calling, $called), ($code, $msg)");
                    }
                    else {
                        # mb subject to retry, need to check for more $code variants
                        $logger->error("failed to request association ($calling, $called), ($code, $msg)");
                    }
                }

                # explicitly close association, this is VERY important line
                $scu->close;
            }
            else {
                # usually is not subject to retry, just log this situation and all unsent files
                $logger->error("failed to create presentation contexts ($calling, $called), ($code, $msg)");
            }
        }
        else {
            # mb problems with memory or association network parameters
            $logger->error("failed to create association ($calling, $called), ($code, $msg)");
        }
    }
    else {
        # think memory is exhausted, die
        $logger->error("failed to create scu ($calling, $called), ($code, $msg)");
    }

    # explicitly destroy scu
    $scu = undef;
}

# print Dumper($studies);

my $ctx = {};

foreach my $study_uid (@studies_uids) {
    my $study         = $studies->{$study_uid};
    my $study_objects = $study->{objects};

    my @dicom_files;
    while ( my ( $instance_uid, $instance_file_name ) = each(%$study_objects) ) {
        push @dicom_files, $instance_file_name;
    }

    $logger->info( "study $study_uid (" . scalar(@dicom_files) . " files)" );
    send_data( $ctx, \@dicom_files, $opt_calling, $opt_called, 10, 131072 );
}

exit 0;

__END__

=head1 NAME

dicom_studies_flow.pl - поиск всех файлов DICOM исследований в указанных каталогах и отправка их на указанный SCP

=head1 SYNOPSIS

dicom_studies_flow.pl [options] host port

  Опции:
    -help               краткое справочное сообщение
    -verbose            увеличить разговорчивость вывода

  Обязательные параметры:
    -dir [path]         добавить указанный путь до каталога к списку проверяемых
    -aet [ae]           задать имя отправляющего приложения (DICOM AE-Title)
    -aec [ae]           задать имя получающего приложения (DICOM AE-Title)

=head1 DESCRIPTION

B<Эта программа> находит в указанных каталогах все DICOM файлы, составляет из них список исследований
и отправляет по указанному адресу

=cut
