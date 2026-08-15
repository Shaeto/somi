#!/usr/bin/perl

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Dicom;
use SOMI::Dicom::Network::SCU;
use SOMI::Utils::Units;
use File::Find;
use Mojo::Log;

my %finishedDicomFiles;
my %sopuidDicomFiles;
my %sourceDicomFiles;

my $files_omitted = 0;
my $files_total   = 0;
my $files_dup     = 0;

my $src_path = $ENV{HOME} . '/images';

my ( $opt_calling, $opt_called ) = ( 'dicom:///somi', 'dicom://127.0.0.1:104/somi' );

#my $logger = Mojo::Log->new( path => './test1.log', level => 'debug' );
# output to stderr
my $logger = Mojo::Log->new( level => 'debug' );

my $x = new SOMI::Dicom::DcmFile();

# ask to stop dicom parsing when reached tag (0020, 000d)
SOMI::Dicom::dcmStopParsingAfterElement( 0x0020, 0x000d );

# now read list of source dicom files and add only NOT processed
find(
    {
        wanted => sub {
            if ( $_ =~ /\.dcm$/i ) {
                $files_total += 1;
                if ( !exists( $finishedDicomFiles{$File::Find::name} ) ) {
                    if ( $x->open($File::Find::name) && $x->dataset ) {
                        my $studyId = $x->dataset->getValueDef( '', 0x0020, 0x000d );
                        my $sopuid  = $x->dataset->getValueDef( '', 0x0008, 0x0018 );
                        if ( exists( $sopuidDicomFiles{$sopuid} ) ) {
                            ++$files_dup;
                            $logger->warn("File [$File::Find::name] duplicate $sopuid");
                        }
                        else {
                            $sopuidDicomFiles{$sopuid} = $File::Find::name;
                        }
                        if ( $studyId eq '' ) {
                            $studyId = $File::Find::name;
                            $logger->warn("File [$File::Find::name] has not StudiId use path");
                        }
                        if ( !exists( $sourceDicomFiles{$studyId} ) ) {
                            $sourceDicomFiles{$studyId} = ();
                        }
                        push( @{ $sourceDicomFiles{$studyId} }, $File::Find::name );
                    }
                    else {
                        $logger->warn("File [$File::Find::name] is NOT dicom file. Skip it");
                    }
                }
                else {
                    $files_omitted += 1;
                }
                if ( $files_total % 100 == 0 ) {
                    $logger->info("Found [$files_total] files");
                }
            }
        },
        follow => 1
    },
    $src_path
);

# return to normal parsing!
SOMI::Dicom::dcmStopParsingAfterElement( 0xffff, 0xffff );

print "total: $files_total, dups: $files_dup\n";

my $start_time = time;
my $total_size = 0;

# time to send
while ( my ( $studyUid, $files ) = each %sourceDicomFiles ) {
    my ( $res, $code, $msg );
    my ( $calling, $called, $timeout, $pdu_size ) = ( $opt_calling, $opt_called, 10, 131072 );

    $logger->info( "Sending study $studyUid, " . scalar(@$files) . " files" );

    my $scu = SOMI::Dicom::Network::SCU->new();
    ( $res, $code, $msg ) = $scu->open( $calling, $called, $timeout, $pdu_size );
    if ($res) {
        ( $res, $code, $msg ) = $scu->createAssociation;
        if ($res) {
            ( $res, $code, $msg ) = $scu->addPresentationContextsFromFiles($files);
            if ($res) {
                ( $res, $code, $msg ) = $scu->requestAssociation;
                if ($res) {
                    foreach my $file ( @{$files} ) {

                        #			$logger->info("Sending image $file");
                        ( $res, $code, $msg ) = $scu->storeFile($file);

                        if ( !$res ) {
                            if ( $code == 520 ) {

                                # receiver is rejected to receive this dicom (mb sop class is disabled or not supported)
                                # retry is not possible
                                $logger->error("Receiver rejected $file for study $studyUid ($code, $msg)");
                            }
                            elsif ( $code == 526 ) {

                                # DIMSE Failed to send message
                                # this code is subject to retry
                                $logger->error("DIMSE Failed to send message, $file for study $studyUid ($code, $msg)");
                            }
                            elsif ( $code == 791 ) {

                                # Peer aborted Association (or never connected)
                                # this code is subject to retry
                                $logger->error("Peer aborted Association, $file for study $studyUid ($code, $msg)");
                            }
                            else {
                                # other error, mb subject for retry
                                $logger->error("Failed to send file $file for study $studyUid ($code, $msg)");
                            }
                        }
                        else {
                            $total_size += -s $file;
                        }
                    }
                }
                else {
                    if ( $code == 769 ) {

                        # DUL Association Rejected
                        # NOT subject to retry
                        $logger->error("association is rejected for study $studyUid ($calling, $called), ($code, $msg)");
                    }
                    elsif ( $code == 795 ) {

                        # Failed to establish association
                        # is subject to retry
                        $logger->error("Failed to establish association for study $studyUid ($calling, $called), ($code, $msg)");
                    }
                    else {
                        # mb subject to retry, need to check for more $code variants
                        $logger->error("failed to request association for study $studyUid ($calling, $called), ($code, $msg)");
                    }
                }

                # explicitly close association, this is VERY important line
                $scu->close;
            }
            else {
                # usually is not subject to retry, just log this situation and all unsent files
                $logger->error("failed to create presentation contexts for study $studyUid ($calling, $called), ($code, $msg)");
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
my $duration = time - $start_time;
$duration = 1 unless $duration;

$logger->warn( "Transfer speed = " . SOMI::Utils::Units::formatSize( $total_size / $duration ) . "/s" );
