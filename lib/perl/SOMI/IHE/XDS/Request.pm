package SOMI::IHE::XDS::Request;

use strict;
use warnings;

use Data::UUID;
use Mojo::URL;

use SOMI::IHE::XDS::Config qw(XDS_RepositoryUID XDS_SourceUID XDS_SOMI_AuthorPerson XDS_SOMI_AuthorInstitution);
use SOMI::IHE::XDS::RegistryPackage;
use SOMI::IHE::XDS::UUID  qw(xds_uuid);
use SOMI::IHE::XDS::Utils qw(xds_add_Association);

use Exporter 'import';

our @EXPORT_OK = (qw(XDS_Register_Study XDS_Register_Report XDS_ProvideAndRegister_Study));

sub XDS_Register_Study {
    my $kos = shift;    # SOMI::IHE::XDS::KOS

    return ( undef, "Study Manifest document is not defined" ) unless $kos;

    my $sr = SOMI::IHE::XDS::RegistryPackage->new();
    return ( undef, "Failed to create SubmissionSet entry" ) unless defined($sr);

    $sr->contentTypeCode( 'Imaging Exam', 'RSNA-ISN' );
    $sr->patientId( $kos->sourcePatientId );
    $sr->sourceId(XDS_SourceUID);
    $sr->authorPerson( $kos->authorPerson );
    $sr->authorInstitution( $kos->authorInstitution );
    $sr->name('Study');
    $sr->description('Radiology Exam');

    my $association = {};
    xds_add_Association( $association, $sr->uid, $kos->uid, "Original" );

    my $request = {
        RegistryObjectList => {
            Identifiable => [
                { ExtrinsicObject => $kos->entry },
                { RegistryPackage => $sr->entry },
                $association,
                {
                    Classification => {
                        id                 => "cl10",
                        classifiedObject   => $sr->uid,
                        classificationNode => xds_uuid('XDSSubmissionSet')
                    }
                }
            ]
        }
    };

    return ( $request, "" );
}

sub XDS_ProvideAndRegister_Study {
    my $kos = shift;    # SOMI::IHE::XDS::KOS

    return ( undef, "Study Manifest document is not defined" ) unless $kos;

    my $sr = SOMI::IHE::XDS::RegistryPackage->new($kos);
    return ( undef, "Failed to create SubmissionSet entry" ) unless defined($sr);

    $sr->contentTypeCode( 'Imaging Exam', 'RSNA-ISN' );
    $sr->patientId( $kos->sourcePatientId );
    $sr->sourceId(XDS_SourceUID);
    $sr->authorPerson( $kos->authorPerson );
    $sr->authorInstitution( $kos->authorInstitution );
    $sr->name('Study');
    $sr->description('Radiology Exam');

    my $association = {};
    xds_add_Association( $association, $sr->uid, $kos->uid, "Original" );

    my $request = {
        RegistryObjectList => {
            Identifiable => [
                { ExtrinsicObject => $kos->entry },
                { RegistryPackage => $sr->entry },
                $association,
                {
                    Classification => {
                        id                 => "cl10",
                        classifiedObject   => $sr->uid,
                        classificationNode => xds_uuid('XDSSubmissionSet')
                    }
                }
            ]
        }
    };

    return ( $request, "" );
}

sub XDS_Register_Report {
    my $oru = shift;    # SOMI::IHE::XDS::ORU

    return ( undef, "Report document is not defined" ) unless $oru;

    my $sr = SOMI::IHE::XDS::RegistryPackage->new($oru);
    return ( undef, "Failed to create SubmissionSet entry" ) unless defined($sr);

    $sr->contentTypeCode( 'Imaging Exam', 'RSNA-ISN' );
    $sr->patientId( $oru->sourcePatientId );
    $sr->sourceId(XDS_SourceUID);
    $sr->authorPerson( $oru->authorPerson );
    $sr->authorInstitution( $oru->authorInstitution );
    $sr->name('Study');
    $sr->description('Radiology Exam');

    my $association = {};
    xds_add_Association( $association, $sr->uid, $oru->uid, "Original" );

    my $request = {
        RegistryObjectList => {
            Identifiable => [
                { ExtrinsicObject => $oru->entry },
                { RegistryPackage => $sr->entry },
                $association,
                {
                    Classification => {
                        id                 => "cl10",
                        classifiedObject   => $sr->uid,
                        classificationNode => xds_uuid('XDSSubmissionSet')
                    }
                }
            ]
        }
    };

    return ( $request, "" );
}

1;
