#!/usr/bin/perl

use v5.10;

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::DateTime;
use SOMI::Model::Worklist;

# example 1
# create and modify order

my $storage_name = 'default';

# open worklist
my $w = SOMI::Model::Worklist->new($storage_name);

# add new order, way 1
# my $uid = SOMI::Dicom::newUid();
# my $o1 = $w->new_order($uid); if you want to provide new order UID
my $o1 = $w->new_order;

$o1->set( 0x0008, 0x0050, 'MyACCNUM' );

#$o1->set('(0008,0050)', 'MyACCNUM');
#$o1->set('AccessionNumber', 'MyACCNUM');

$o1->set( 'StudyDescription',              'Test Study' );
$o1->set( 'PatientName',                   'Test Patient' );
$o1->set( 'PatientID',                     'Test Patient ID' );
$o1->set( 'RequestingPhysician',           'Test Req Phys' );
$o1->set( 'RequestedProcedureDescription', 'Test Req Proc Descr' );
$o1->set( 'StudyInstanceUID',              SOMI::Dicom::newUid() );

$o1->set( 'RequestedProcedureCodeSequence[0].CodeValue',              'SOMECODE' );
$o1->set( 'RequestedProcedureCodeSequence[0].CodingSchemeDesignator', 'DEMO' );
$o1->set( 'RequestedProcedureCodeSequence[0].CodeMeaning',            'NO IDEAS' );

$o1->set( 'ScheduledProcedureStepID', int( rand(65535) ) );

$o1->set( 'ScheduledProcedureStepSequence[0].Modality',                'MR' );
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledStationAETitle', 'HORNCAR' );
$o1->set(
    'ScheduledProcedureStepSequence[0].ScheduledProcedureStepStartDate',
    SOMI::Utils::DateTime::format_datetime( time, '%Y%m%d' )
);
$o1->set(
    'ScheduledProcedureStepSequence[0].ScheduledProcedureStepStartTime',
    SOMI::Utils::DateTime::format_datetime( time + 2 * 60 * 60, '%H%M%S' )
);
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledPerformingPhysicianName',                        'Lecter MD' );
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledProcedureStepDescription',                       'Roasted Exam' );
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledProtocolCodeSequence[0].CodeValue',              '0000001' );
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledProtocolCodeSequence[0].CodingSchemeDesignator', 'DHL1' );
$o1->set( 'ScheduledProcedureStepSequence[0].ScheduledProtocolCodeSequence[0].CodeMeaning',            ' you know' );

$o1->set( 'RequestedProcedureID', 'IMG' . int( rand(65535) ) );

if ( $o1->store ) {
    my $order_uid = $o1->uid;
    say "Succesfuly created new order " . $order_uid;

    # you can continue to use $o1, modify fields and run ->update but we will create o2
    $o1 = undef;

    # get previously create order
    my ( $o2, $code, $msg ) = $w->get_order($order_uid);
    if ( defined($o2) ) {
        say "Succesfuly retrieved order " . $order_uid;

        # now change it
        $o2->set( 'PatientName', 'Test U-Patient' );
        if ( $o2->update ) {
            say "Succesfuly updated order " . $order_uid;
        }
    }
}
else {
    warn "Failed to add new order !";
}

# second, "fast" way
# use top level methods Worklist::create_order, Worklist::update_order, Worklist::delete_order
