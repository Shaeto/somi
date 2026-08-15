package SOMI::IHE::XDS::KOS;

use strict;
use warnings;

use Data::Dumper;

use parent 'SOMI::IHE::XDS::Document';

use Mojo::URL;
use Mojo::Parameters;

use Digest::SHA;
use SOMI::Dicom;
use SOMI::Utils::Web;
use SOMI::Utils::DicomDate;

use SOMI::IHE::XDS::Config
  qw(XDS_RepositoryUID XDS_SOMIAssigningAuthorityUniversalID XDS_SOMIAssigningAuthorityUniversalIDType XDS_ValidateEventCode XDS_ValidateTypeCode XDS_SOMI_AuthorInstitution XDS_SOMI_AuthorPerson XDS_SOMI_AuthorRole);
use SOMI::IHE::XDS::UUID  qw(xds_uuid);
use SOMI::IHE::XDS::Codes qw(XDS_findEventCode XDS_findTypeCode);
use SOMI::IHE::XDS::Utils
  qw(xds_add_Slots xds_add_LocalizedString xds_add_Classification xds_add_ExternalIdentifier xds_add_objectRef);

use constant SOURCE_FIELDS =>
  qw(StudyID StudyTime AccessionNumber ReferringPhysicianName ReferencedPerformedProcedureStepSequence PatientName PatientID PatientBirthDate PatientSex StudyInstanceUID StudyID);

sub new {
    my $self = shift->SUPER::new(@_);

    return undef unless $self;

    $self->{_document} = undef;
    $self->{_manifest} = undef;

    $self->meta->{type} = 'SOMI::IHE::XDS::KOS';
    $self->mimeType('application/dicom');

    return $self;
}

sub load {
    my $self = shift->SUPER::load(@_);
}

sub store {
    my $self = shift;

    my $manifest = $self->manifest;

    return 0 unless $manifest;

    return 0 unless $self->SUPER::store;

    my $manifest_path = $self->path . '/body';

    return $manifest->save($manifest_path);
}

sub manifest {
    my $self = shift;

    return $self->{_manifest} if defined( $self->{_manifest} );

    my $path = $self->path;

    return undef unless defined($path);

    my $manifest_path = $path . '/body';

    my $kos = SOMI::Dicom::DcmFile->new();

    return undef unless $kos->open($manifest_path);

    $self->{_manifest} = $kos;

    return $kos;
}

sub create {
    my $self = shift;

    my $study    = shift;    # SOMI::Model::Study
    my $base_uri = shift;    # Mojo::URL

    return undef unless defined($study);

    my $dst_ae = $study->dst_ae;

    my $kos_dfile = SOMI::Dicom::DcmFile->new();
    return undef unless defined $kos_dfile;

    $kos_dfile->create();
    return undef unless $kos_dfile->is_ok;

    my $kos = $kos_dfile->dataset;

    $self->mimeType('application/dicom');

    $self->display_name( "Rad Exam "
          . $study->dataset->getValueDef( '', 'AccessionNumber' ) . ", "
          . $study->dataset->getValueDef( '', 'Modality' ) );

    my ( $authorPerson, $authorRole, $authorInstitution, $authorSpecialty );

    ( $authorPerson, $authorRole ) = ( $study->dataset->getValueDef( '', 'PerformingPhysicianName' ), 'Performing Physician' )
      unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $study->dataset->getValueDef( '', 'OperatorsName' ), 'Operator' ) unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $study->dataset->getValueDef( '', 'ReferringPhysicianName' ), 'Referring Physician' )
      unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $study->dataset->getValueDef( '', 'ContentCreatorName' ), 'Content Creator' )
      unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $study->dataset->getValueDef( '', 'ConsultingPhysicianName' ), 'Consulting Physician' )
      unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( XDS_SOMI_AuthorPerson, XDS_SOMI_AuthorRole ) unless $authorPerson;

    $authorInstitution = $study->dataset->getValueDef( XDS_SOMI_AuthorInstitution, 'InstitutionName' );
    $authorSpecialty   = '';

    $self->authorPerson($authorPerson);
    $self->authorRole($authorRole);
    $self->authorInstitution($authorInstitution);
    $self->authorSpecialty($authorSpecialty);

    my $patient = $study->patient;

    if ($patient) {
        my $ueid  = $study->dataset->find('IssuerOfPatientIDQualifiersSequence[0].UniversalEntityID');
        my $ueidt = $study->dataset->find('IssuerOfPatientIDQualifiersSequence[0].UniversalEntityIDType');

        my ( $pid_aa, $pid_aa_type );

        $pid_aa = $ueid->getValue if defined($ueid);
        $pid_aa = XDS_SOMIAssigningAuthorityUniversalID
          unless defined($pid_aa) && length($pid_aa);    # TODO: check if it is real ISO !!!

        $pid_aa_type = $ueidt->getValue if defined($ueidt);
        $pid_aa_type = XDS_SOMIAssigningAuthorityUniversalIDType
          unless defined($pid_aa_type) && length($pid_aa_type);    # TODO: check if it is real ISO !!!

        $self->sourcePatientId( $patient->id . "^^^&$pid_aa&$pid_aa_type" );
        $self->sourcePatientName( $patient->name );
        $self->sourcePatientGender( $patient->sex );

        my $bdt = SOMI::Utils::DicomDate::dateandtime_to_time( $patient->dob, $patient->dot );

        if ($bdt) {
            $self->sourcePatientBirthDate( SOMI::Utils::DicomDate::time_to_dateandtime($bdt) );
        }
    }

    # make new document uid (OID)
    $kos->set( 'SOPInstanceUID',    $self->uid(2) );
    $kos->set( 'SOPClassUID',       '1.2.840.10008.5.1.4.1.1.88.59' );
    $kos->set( 'Modality',          'KO' );
    $kos->set( 'SeriesDescription', 'Manifest' );

    foreach (SOURCE_FIELDS) {
        $kos->copy( $_, $study->dataset );
    }

    # create "Current Requested Procedure Evidence Sequence" (0040,A375) containing Full set of Composite SOP Instances
    my $eseq = "CurrentRequestedProcedureEvidenceSequence[0]";
    $kos->set( "$eseq.StudyInstanceUID", $study->uid );

    my $eventCodeList = {};
    my $typeCodeList  = {};

    for ( my $si = 0 ; $si < $study->num ; $si++ ) {
        my $series = $study->series($si);

        if ($series) {
            my $modality = $series->modality;
            my ( $event_code, $event_codingScheme, $event_display ) = XDS_findEventCode( 'CT', 'DCM' );
            if ( defined($event_code) ) {
                $eventCodeList->{"$event_code$event_codingScheme$event_display"} =
                  [ $event_code, $event_codingScheme, $event_display ];
            }

            my $rssp = "$eseq.ReferencedSeriesSequence[$si]";
            $kos->set( "$rssp.SeriesInstanceUID", $series->uid );

            if ( defined($dst_ae) && length($dst_ae) ) {
                $kos->set( "$rssp.RetrieveAETitle", $dst_ae );

                $kos->set( "$rssp.RetrieveLocationUID", XDS_RepositoryUID );
            }

            for ( my $i = 0 ; $i < $series->num ; $i++ ) {
                my $obj = $series->object($i);

                if ($obj) {
                    my $aregs = $obj->anatomic_regions;
                    if ($aregs) {
                        foreach ( @{$aregs} ) {
                            if (XDS_ValidateEventCode) {
                                ( $event_code, $event_codingScheme, $event_display ) = XDS_findEventCode( $_->[0], $_->[1] );
                                $eventCodeList->{ $_->[0] . $_->[1] . $_->[2] } = $_ if defined($event_code);
                            }
                            else {
                                $eventCodeList->{ $_->[0] . $_->[1] . $_->[2] } = $_;
                            }
                        }
                    }

                    my $pcodes = $obj->procedure_codes;
                    if ($pcodes) {
                        foreach ( @{$pcodes} ) {
                            if (XDS_ValidateTypeCode) {
                                ( $event_code, $event_codingScheme, $event_display ) = XDS_findTypeCode( $_->[0], $_->[1] );
                                $typeCodeList->{ $_->[0] . $_->[1] . $_->[2] } = $_ if defined($event_code);
                            }
                            else {
                                $typeCodeList->{ $_->[0] . $_->[1] . $_->[2] } = $_;
                            }
                        }
                    }

                    my $rsip = "$rssp.ReferencedSOPSequence[$i]";

                    $kos->set( "$rsip.ReferencedSOPInstanceUID", $obj->uid );
                    $kos->set( "$rsip.ReferencedSOPClassUID",    $obj->class );
                }
            }

            if ( defined $base_uri ) {
                my $uri = $base_uri->clone;
                my ( $ru_base, $ru_params ) =
                  SOMI::Utils::Web::get_series_retrieve_uri( $study->storage_name, $study->uid, $series->uid );
                $uri->path($ru_base);
                $uri->query( Mojo::Parameters->new( @{$ru_params} ) );
                $kos->set( "$rssp.WADORSRetrievalSequence[0].RetrieveURL", $uri->to_abs );
            }
        }
    }
    $self->eventCodeList( [ values %{$eventCodeList} ] );
    $self->typeCodeList( [ values %{$typeCodeList} ] );

    my ( $cdate, $ctime ) = SOMI::Utils::DicomDate::time_to_dateandtime( $self->created );
    $kos->set( 'ContentDate', $cdate );
    $kos->set( 'ContentTime', $ctime );

    $kos->set( 'ConceptNameCodeSequence[0].CodeValue',              '113030' );
    $kos->set( 'ConceptNameCodeSequence[0].CodingSchemeDesignator', 'DCM' );
    $kos->set( 'ConceptNameCodeSequence[0].CodeMeaning',            'Manifest' );

    if ( defined $base_uri ) {
        my $uri = $base_uri->clone;
        my ( $ru_base, $ru_params ) = SOMI::Utils::Web::get_study_retrieve_uri( $study->storage_name, $study->uid );
        $uri->path($ru_base);
        $uri->query( Mojo::Parameters->new( @{$ru_params} ) );
        $kos->set( 'WADORSRetrievalSequence[0].RetrieveURL',       $uri->to_abs );
        $kos->set( "$eseq.WADORSRetrievalSequence[0].RetrieveURL", $uri->to_abs );
    }

    #    WADORetrievalSequence[0].RetrieveURI;
    #    WADORSRetrievalSequence[0].RetrieveURL;
    #    XDSRetrievalSequence

    return 0 unless $self->SUPER::create;

    $self->{_manifest} = $kos_dfile;

    return 1;
}

sub entry {
    my $self = shift;

    my $manifest_path = $self->path . "/body";

    my ( $manifest_hash, $manifest_size ) = ( '', 0 );

    if ( -f $manifest_path ) {
        my $sha = Digest::SHA->new('sha1');

        if ($sha) {
            $sha->addfile($manifest_path);
            $manifest_hash = $sha->hexdigest;
        }

        $manifest_size = -s $manifest_path;
    }
    else {
        warn "file $manifest_path is not accessible - cant calculate hash and size";
    }

    my ( $cdate, $ctime ) = SOMI::Utils::DicomDate::time_to_dateandtime( $self->created );
    my ( $sdate, $stime ) = SOMI::Utils::DicomDate::time_to_dateandtime(
        SOMI::Utils::DicomDate::dateandtime_to_time(
            $self->manifest->getValueDef( $cdate, 'StudyDate' ),
            $self->manifest->getValueDef( $cdate, 'StudyTime' )
        )
    );

    my $sourcePatientInfo = [];
    push @{$sourcePatientInfo}, "PID-3|" . $self->sourcePatientId        if length( $self->sourcePatientId        || '' );
    push @{$sourcePatientInfo}, "PID-5|" . $self->sourcePatientName      if length( $self->sourcePatientName      || '' );
    push @{$sourcePatientInfo}, "PID-7|" . $self->sourcePatientBirthDate if length( $self->sourcePatientBirthDate || '' );
    push @{$sourcePatientInfo}, "PID-8|" . $self->sourcePatientGender    if length( $self->sourcePatientGender    || '' );

    my $fields = {
        languageCode       => "en-us",
        serviceStartTime   => "$sdate$stime",
        creationTime       => "$cdate$ctime",
        sourcePatientId    => $self->sourcePatientId,
        sourcePatientInfo  => $sourcePatientInfo,
        hash               => $manifest_hash,
        size               => $manifest_size,
        repositoryUniqueId => XDS_RepositoryUID,

        # urn:ihe:iti:xds:2013:referenceIdList
    };

    my $doc = { id => $self->uid, mimeType => "application/dicom", objectType => xds_uuid('XDSDocumentEntry') };

    xds_add_Slots( $doc, $fields );

    xds_add_LocalizedString( $doc, "Name",        $self->display_name );
    xds_add_LocalizedString( $doc, "Description", "Manifest for " . $self->display_name );

    my $eventCodeList = $self->eventCodeList;
    if ($eventCodeList) {
        foreach ( @{$eventCodeList} ) {
            xds_add_Classification(
                $doc, $self->uid,
                xds_uuid('XDSDocumentEntry.eventCodeList'),
                { codingScheme => $_->[1] },
                $_->[0], $_->[2]
            );
        }
    }

    my $typeCodeList = $self->typeCodeList;
    if ( $typeCodeList && scalar( @{$typeCodeList} ) ) {
        xds_add_Classification(
            $doc, $self->uid,
            xds_uuid('XDSDocumentEntry.typeCode'),
            { codingScheme => $typeCodeList->[0]->[1] },
            $typeCodeList->[0]->[0],
            $typeCodeList->[0]->[2]
        );
    }
    else {
        xds_add_Classification(
            $doc, $self->uid,
            xds_uuid('XDSDocumentEntry.typeCode'),
            { codingScheme => 'LOINC' },
            "18748-4", "Diagnostic Imaging Report"
        );
    }

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSDocumentEntry.practiceSettingCode'),
        { codingScheme => 'RSNA-ISN' },
        "Radiology", "Radiology"
    );

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSDocumentEntry.healthcareFacilityTypeCode'),
        { codingScheme => 'RSNA-ISN' },
        "GENERAL HOSPITAL",
        "GENERAL HOSPITAL"
    );

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSDocumentEntry.formatCode'),
        { codingScheme => '1.2.840.10008.2.6.1' },
        "1.2.840.10008.5.1.4.1.1.88.59",
        "Key Object Selection Document"
    );

    if ( $self->authorPerson ) {
        my $auth = { authorPerson => $self->authorPerson };
        $auth->{authorInstitution} = $self->authorInstitution if defined( $self->authorInstitution() );
        $auth->{authorRole}        = $self->authorRole        if defined( $self->authorRole() );
        $auth->{authorSpecialty}   = $self->authorSpecialty   if defined( $self->authorSpecialty() );
        xds_add_Classification( $doc, $self->uid, xds_uuid('XDSDocumentEntry.author'), $auth );
    }

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSDocumentEntry.classCode'),
        { codingScheme => 'RSNA ISN' },
        "Imaging Exam", "Imaging Exam"
    );

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSDocumentEntry.confidentialityCode'),
        { codingScheme => '2.16.840.1.113883.5.25' },
        "N", "Normal"
    );

    xds_add_ExternalIdentifier( $doc, $self->uid, xds_uuid('XDSDocumentEntry.patientId'),
        "XDSDocumentEntry.patientId", $self->sourcePatientId );

    xds_add_ExternalIdentifier( $doc, $self->uid, xds_uuid('XDSDocumentEntry.uniqueId'), "XDSDocumentEntry.uniqueId", $self->uid );

    return $doc;
}

sub description {
    my $self = shift;

    return "Radiology Exam";
}

1;
