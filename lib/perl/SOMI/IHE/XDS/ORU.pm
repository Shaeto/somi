package SOMI::IHE::XDS::ORU;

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
  qw(XDS_RepositoryUID XDS_SOMIAssigningAuthorityUniversalID XDS_SOMIAssigningAuthorityUniversalIDType XDS_ValidateEventCode XDS_ValidateTypeCode XDS_SOMI_AuthorPerson XDS_SOMI_AuthorRole);
use SOMI::IHE::XDS::UUID  qw(xds_uuid);
use SOMI::IHE::XDS::Codes qw(XDS_findEventCode XDS_findTypeCode);
use SOMI::IHE::XDS::Utils
  qw(xds_add_Slots xds_add_LocalizedString xds_add_Classification xds_add_ExternalIdentifier xds_add_objectRef);

use constant SOURCE_FIELDS =>
  qw(StudyID StudyTime AccessionNumber ReferringPhysicianName ReferencedPerformedProcedureStepSequence PatientName PatientID PatientBirthDate PatientSex StudyInstanceUID StudyID);

sub new {
    my $self = shift->SUPER::new(@_);

    return undef unless $self;

    $self->{_pdf} = undef;

    $self->meta->{type} = 'SOMI::IHE::XDS::ORU';
    $self->mimeType('application/pdf');

    return $self;
}

sub load {
    my $self = shift->SUPER::load(@_);
}

sub store {
    my $self = shift;

    my $pdf = $self->pdf;

    return 0 unless $self->SUPER::store();

    $pdf->save( $self->path . "/body" );

    return 1;
}

sub pdf {
    my $self = shift;

    return $self->{_pdf} if defined( $self->{_pdf} );

    require PDF::API2::Simple;

    my $path = $self->path . "/body";

    $self->{_pdf} = -s "$path" ? PDF::API2::Simple->open( 'open_file' => $self->path . "/body" ) : PDF::API2::Simple->new;

    return $self->{_pdf};
}

sub create {
    my $self = shift;

    my $hl7 = shift;    # SOMI::Model::HL7

    #    my $base_uri = shift;    # Mojo::URL

    return undef unless defined($hl7);

    my $msg = $hl7->message;

    return undef unless defined($msg);

    my $pdf;

    require PDF::API2::Simple;

    #    eval {
    my @OBX = $msg->getSegmentsByName('OBX');

    my @lines = map { my $f = $_->getField(5); defined($f) ? "$f" : " " } @OBX;
    $pdf = PDF::API2::Simple->new;
    $pdf->add_font('VerdanaBold');
    $pdf->add_font('Verdana');
    $pdf->add_page();

    foreach my $line (@lines) {
        $pdf->text( $line, autoflow => 'on' );
    }

    $self->{_pdf} = $pdf;

    #    };

    $self->uid(2);

    $self->mimeType('application/pdf');

    $self->display_name( "Observation Result: " . $hl7->patientId . ", " . $hl7->patientName );

    my ( $authorPerson, $authorRole, $authorInstitution, $authorSpecialty ) = $hl7->author;
    ( $authorPerson, $authorRole ) = ( XDS_SOMI_AuthorPerson, XDS_SOMI_AuthorRole ) unless $authorPerson;

    $self->authorPerson($authorPerson);
    $self->authorRole($authorRole);
    $self->authorInstitution($authorInstitution);
    $self->authorSpecialty($authorSpecialty);

    my ( $pid_aa, $pid_aa_type );

    $pid_aa      = XDS_SOMIAssigningAuthorityUniversalID;
    $pid_aa_type = XDS_SOMIAssigningAuthorityUniversalIDType;
    my $pid = $hl7->patientId;

    $pid .= "^^^&$pid_aa&$pid_aa_type" unless $pid =~ /\^\^\^/;

    $self->sourcePatientId($pid);
    $self->sourcePatientName( $hl7->patientName );
    $self->sourcePatientGender( $hl7->patientGender );

    my $bdt = $hl7->patientBirthDate;

    if ($bdt) {
        $self->sourcePatientBirthDate($bdt);
    }

    my $eventCodeList = {};
    my $typeCodeList  = {};

    $self->eventCodeList( [ values %{$eventCodeList} ] );
    $self->typeCodeList( [ values %{$typeCodeList} ] );

    return 0 unless $self->SUPER::create;

    return 1;
}

sub entry {
    my $self = shift;

    my $pdf_path = $self->path . "/body";

    my ( $pdf_hash, $pdf_size ) = ( '', 0 );

    if ( -f $pdf_path ) {
        my $sha = Digest::SHA->new('sha1');

        if ($sha) {
            $sha->addfile($pdf_path);
            $pdf_hash = $sha->hexdigest;
        }

        $pdf_size = -s $pdf_path;
    }
    else {
        warn "file $pdf_path is not accessible - cant calculate hash and size";
    }

    my ( $cdate, $ctime ) = SOMI::Utils::DicomDate::time_to_dateandtime( $self->created );

    my $sourcePatientInfo = [];
    push @{$sourcePatientInfo}, "PID-3|" . $self->sourcePatientId        if length( $self->sourcePatientId        || '' );
    push @{$sourcePatientInfo}, "PID-5|" . $self->sourcePatientName      if length( $self->sourcePatientName      || '' );
    push @{$sourcePatientInfo}, "PID-7|" . $self->sourcePatientBirthDate if length( $self->sourcePatientBirthDate || '' );
    push @{$sourcePatientInfo}, "PID-8|" . $self->sourcePatientGender    if length( $self->sourcePatientGender    || '' );

    my $fields = {
        languageCode       => "en-us",
        serviceStartTime   => "$cdate$ctime",
        creationTime       => "$cdate$ctime",
        sourcePatientId    => $self->sourcePatientId,
        sourcePatientInfo  => $sourcePatientInfo,
        hash               => $pdf_hash,
        size               => $pdf_size,
        repositoryUniqueId => XDS_RepositoryUID,

        # urn:ihe:iti:xds:2013:referenceIdList
    };

    my $doc = { id => $self->uid, mimeType => "application/pdf", objectType => xds_uuid('XDSDocumentEntry') };

    xds_add_Slots( $doc, $fields );

    xds_add_LocalizedString( $doc, "Name",        $self->display_name );
    xds_add_LocalizedString( $doc, "Description", $self->description );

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
        { codingScheme => '1.3.6.1.4.1.19376.1.2.3' },
        "urn:ihe:rad:PDF", "urn:ihe:rad:PDF"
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
        { codingScheme => 'RSNA-ISN' },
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

    return "Observation Result";
}

1;
