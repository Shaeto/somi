package SOMI::IHE::XDS::RegistryPackage;

use strict;
use warnings;

use Data::UUID;
use SOMI::Dicom;
use SOMI::IHE::XDS::UUID qw(xds_uuid);
use SOMI::IHE::XDS::Utils
  qw(xds_add_Slots xds_add_LocalizedString xds_add_Classification xds_add_ExternalIdentifier xds_add_objectRef);
use SOMI::IHE::XDS::Config qw(XDS_SOMI_AuthorPerson XDS_SOMI_AuthorInstitution);

sub new {
    my $class = shift;

    my $self = {
        _tmpid => 1,

        #	_uid => 'urn:uuid:' . lc(Data::UUID->new->create_str),
        _uid  => SOMI::Dicom::newUid,
        _meta => {
            type               => 'SOMI::IHE::XDS::RegistryPackage',
            created            => time,
            _name              => '',
            _description       => '',
            _contentTypeCode   => { code => '', codingScheme => '' },
            _authorPerson      => XDS_SOMI_AuthorPerson,
            _authorInstitution => XDS_SOMI_AuthorInstitution,
            _authorRole        => '',
            _authorSpecialty   => '',
            _sourceId          => '',
            _patientId         => ''
        }
    };

    bless $self, $class;

    return $self;
}

sub uid {
    my $self = shift;

    return $self->{_uid};
}

sub meta {
    my $self = shift;
    my $meta = shift;

    $self->{_meta} = $meta if defined($meta);

    return $self->{_meta};
}

sub created {
    my $self = shift;

    return $self->meta->{created};
}

sub name {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_name} = $value if defined($value);

    return $self->meta->{_name};
}

sub description {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_description} = $value if defined($value);

    return $self->meta->{_description};
}

sub contentTypeCode {
    my $self         = shift;
    my $value        = shift;
    my $codingScheme = shift;

    $self->meta->{_contentTypeCode}->{code}         = $value        if defined($value);
    $self->meta->{_contentTypeCode}->{codingScheme} = $codingScheme if defined($codingScheme);

    return $self->meta->{_contentTypeCode};
}

sub authorPerson {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorPerson} = $value if defined($value);

    return $self->meta->{_authorPerson};
}

sub authorInstitution {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorInstitution} = $value if defined($value);

    return $self->meta->{_authorInstitution};
}

sub authorRole {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorRole} = $value if defined($value);

    return $self->meta->{_authorRole};
}

sub authorSpecialty {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorSpecialty} = $value if defined($value);

    return $self->meta->{_authorSpecialty};
}

sub sourceId {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_sourceId} = $value if defined($value);

    return $self->meta->{_sourceId};
}

sub patientId {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_patientId} = $value if defined($value);

    return $self->meta->{_patientId};
}

sub entry {
    my $self = shift;

    my ( $cdate, $ctime ) = SOMI::Utils::DicomDate::time_to_dateandtime(time);

    my $fields = { submissionTime => "$cdate$ctime" };

    my $doc = { id => $self->uid };

    xds_add_Slots( $doc, $fields );

    xds_add_LocalizedString( $doc, "Name",        $self->name );
    xds_add_LocalizedString( $doc, "Description", $self->description );

    xds_add_Classification(
        $doc,
        $self->uid,
        xds_uuid('XDSSubmissionSet.author'),
        {
            authorPerson      => $self->authorPerson,
            authorInstitution => $self->authorInstitution
        }
    );

    xds_add_Classification(
        $doc, $self->uid,
        xds_uuid('XDSSubmissionSet.contentTypeCode'),
        { codingScheme => $self->meta->{_contentTypeCode}->{codingScheme} },
        $self->meta->{_contentTypeCode}->{code},
        $self->meta->{_contentTypeCode}->{code}
    );

    xds_add_ExternalIdentifier( $doc, $self->uid, xds_uuid('XDSSubmissionSet.patientId'),
        "XDSSubmissionSet.patientId", $self->patientId );

    xds_add_ExternalIdentifier( $doc, $self->uid, xds_uuid('XDSSubmissionSet.uniqueId'), "XDSSubmissionSet.uniqueId", $self->uid );

    xds_add_ExternalIdentifier( $doc, $self->uid, xds_uuid('XDSSubmissionSet.sourceId'),
        "XDSSubmissionSet.sourceId", $self->sourceId );

    return $doc;
}

1;
