#!/usr/bin/perl

use strict;
use warnings;

use SOMI::Lib;

use URI::Escape;

use SOMI::Dicom;
use SOMI::Dicom::UID;
use SOMI::Dicom::Network::SCU;

my $x = new SOMI::Dicom::DcmFile();

$x->open('./test_order.dcm');

my $dset = $x->dataset();

#my ($opt_calling, $opt_called) = ('dicom:///somi', 'dicom://127.0.0.1:104/somi');
my ( $opt_calling, $opt_called ) = ( 'dicom://localhost/QIDO', 'dicom://' . uri_escape('/var/run/somi/qido.sock') . '/default' );

my ( $res, $code, $msg );

my $scu = SOMI::Dicom::Network::SCU->new();
my ( $calling, $called, $timeout, $pdu_size ) = ( $opt_calling, $opt_called, 10, 131072 );
( $res, $code, $msg ) = $scu->open( $calling, $called, $timeout, $pdu_size );
if ($res) {
    ( $res, $code, $msg ) = $scu->createAssociation;
    if ($res) {
        ( $res, $code, $msg ) = $scu->addPresentationContext(
            SOMI::Dicom::UID::UID_UnifiedProcedureStepPushSOPClass,
            [
                SOMI::Dicom::UID::UID_LittleEndianExplicitTransferSyntax,
                SOMI::Dicom::UID::UID_LittleEndianImplicitTransferSyntax
            ]
        );
        if ($res) {
            ( $res, $code, $msg ) = $scu->requestAssociation;
            if ($res) {
                my $uid =
                  '';    # it is OKAY to use empty UPS UID in the N-CREATE request, in this case SCP will make and assign new uid
                ( $res, $code, $msg ) = $scu->createUPS( $uid, $x->dataset );

                if ($res) {

                    # dicom request is okay but lets check dimse status
                    ( $code, $msg ) = $scu->getLastStatusCode;

                    if ( $code != 0x0000 ) {
                        warn "failed to add new worklist item $code, $msg";
                    }
                    else {
                        my $wuid = ( $scu->getLastAffectedSOPInstanceUID() || $uid );
                        print "Success! we created new Workitem $wuid\n";

                        # okay now lets try to modify UPS
                        my $update_dset = SOMI::Dicom::Dataset->new;
                        $update_dset->create;

                        # change some fields
                        $update_dset->set( 'ScheduledProcedureStepSequence[0].ScheduledStationAETitle',          'CHANGED' );
                        $update_dset->set( 'ScheduledProcedureStepSequence[0].ScheduledPerformingPhysicianName', 'DOLPHINE^ITSME' );
                        $update_dset->set( 'ScheduledProcedureStepSequence[0].ScheduledProtocolCodeSequence[0].CodeMeaning',
                            'CODE-IT' );
                        $update_dset->set( 'PatientName', 'BODY^TEST' );
                        ( $res, $code, $msg ) = $scu->updateUPS( $wuid, $update_dset );

                        if ($res) {
                            ( $code, $msg ) = $scu->getLastStatusCode;

                            if ( $code != 0x0000 ) {
                                warn "failed to modify worklist item $code, $msg";
                            }
                            else {
                                print "Success! we modified Workitem $wuid\n";

                                # okay, lets remove order
                                ( $res, $code, $msg ) = $scu->deleteUPS($wuid);

                                if ($res) {
                                    ( $code, $msg ) = $scu->getLastStatusCode;

                                    if ( $code != 0x0000 ) {
                                        warn "failed to delete worklist item $wuid: $code, $msg";
                                    }
                                    else {
                                        print "Success! we deleted Workitem $wuid\n";
                                    }
                                }
                                else {
                                    warn "failed to send n-delete to remove worklist item, $code, $msg";
                                }
                            }
                        }
                        else {
                            warn "failed to send n-set to modify worklist item, $code, $msg";
                        }
                    }
                }
                else {
                    warn "failed to send n-create to add new worklist item, $code, $msg";
                }
            }
            else {
                # Failed to request association to remote device
                warn "Failed to request association to remote device, $code, $msg";
            }
        }
        else {
            # Failed to add UPS presentation contexts
            warn "Failed to add UPS presentation contexts, $code, $msg";
        }
    }
    else {
        # Failed to create association structures
        warn "Failed to create association structures, $code, $msg";
    }
}
else {
    # failed to to initialize Dicom SCU
    warn "Failed to initialize Dicom SCU, $code, $msg";
}
