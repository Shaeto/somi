package SOMI::IHE::XDS::Config;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Model::XDS;

use Exporter 'import';

our @EXPORT_OK = (
    qw( XDS_RepositoryUID XDS_SourceUID XDS_BasePath XDS_LocalServices XDS_WadoRSBaseURI XDS_SOMIAssigningAuthorityUniversalID
      XDS_SOMIAssigningAuthorityUniversalIDType XDS_SOMI_AuthorPerson XDS_SOMI_AuthorRole XDS_SOMI_AuthorInstitution XDS_ValidateEventCode XDS_ValidateTypeCode
      XDS_GetRegisterEndpoint XDS_GetUpdateEndpoint )
);

# PLEASE CHANGE THIS TO REAL ADDRESS OF THE TEST ROUTER!!!!
my $Config_SOMI_Router_Services = { 'wadors' => { address => '172.16.2.184', use_tls => 0 } };

my $Config_SOMI_ValidateEventCode = 1;
my $Config_SOMI_ValidateTypeCode  = 1;

# do not touch other
my $Config_SOMI_Router_XDS_Base_Path = SOMI::Const::VAR_PATH . '/xds';

my ( $xds, $ls, $lr, $rr );

sub xds {
    return $xds if defined($xds);

    $xds = SOMI::Model::XDS->new;

    return $xds;
}

sub ls {
    return $ls if defined($ls);
    $ls = xds->ls(0);
    return $ls;
}

sub lr {
    return $lr if defined($lr);
    $lr = xds->lr(0);
    return $lr;
}

sub rr {
    return $rr if defined($rr);
    $rr = xds->rr(0);
    return $rr;
}

sub XDS_RepositoryUID {

    #    return $Config_SOMI_Router_RepositoryUID;
    return lr->xlrRepositoryUID;
}

sub XDS_SourceUID {

    #    return $Config_SOMI_Router_SourceUID;
    return ls->xlsSourceUID;
}

sub XDS_BasePath {
    return $Config_SOMI_Router_XDS_Base_Path;
}

sub XDS_LocalServices {
    return $Config_SOMI_Router_Services;
}

sub XDS_GetRegisterEndpoint {
    return rr->xrrDocRegisterEndpoint;
}

sub XDS_GetUpdateEndpoint {
    return rr->xrrDocUpdateEndpoint;
}

sub XDS_WadoRSBaseURI {
    return undef unless exists( $Config_SOMI_Router_Services->{'wadors'} );

    return ( $Config_SOMI_Router_Services->{'wadors'}->{use_tls} ? "https" : "http" ) . "://"
      . $Config_SOMI_Router_Services->{'wadors'}->{address};
}

sub XDS_SOMIAssigningAuthorityUniversalID {
    return ls->xlsAAUniversalID;
}

sub XDS_SOMIAssigningAuthorityUniversalIDType {
    return ls->xlsAAUniversalIDType;
}

sub XDS_SOMI_AuthorPerson {
    return ls->xlsDefaultAuthorPerson;
}

sub XDS_SOMI_AuthorRole {
    return ls->xlsDefaultAuthorRole;
}

sub XDS_SOMI_AuthorInstitution {
    return ls->xlsDefaultAuthorInstitution;
}

sub XDS_ValidateEventCode {
    return $Config_SOMI_ValidateEventCode;
}

sub XDS_ValidateTypeCode {
    return $Config_SOMI_ValidateTypeCode;
}

1;
