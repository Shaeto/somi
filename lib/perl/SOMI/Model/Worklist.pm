package SOMI::Model::Worklist;

use strict;
use warnings;

use URI::Escape;

use SOMI::Const;
use SOMI::Model::Order;
use SOMI::Dicom::Dataset;
use SOMI::Dicom::Network::SCU;

# TODO: implement support for Transaction UID (0008,1195), read PS3.4 > Unified Procedure Step Service and SOP Classes (Normative) > DIMSE Service Groups

#### Class Methods ####

sub new {

    # constructor
    my $class   = shift;
    my $storage = shift;

    $storage = 'default' unless defined($storage);

    my $self = {
        storage      => $storage,
        ups_aet      => 'WORKLIST',
        ups_aec      => $storage,
        ups_host     => SOMI::Const::QIDO_HOST,
        ups_port     => SOMI::Const::QIDO_PORT,
        ups_timeout  => 10,
        ups_pdu_size => 131072
    };

    bless $self, $class;

    return $self;
}

sub _callingAddress {
    my $self = shift;

    return 'dicom:///' . $self->{ups_aet};
}

sub _calledAddress {
    my $self = shift;

    if ( substr( $self->{ups_host}, 0, 1 ) eq '/' ) {

        # we call unix domain socket
        return 'dicom://' . uri_escape( $self->{ups_host} ) . '/' . $self->{ups_aec};
    }
    return 'dicom://' . $self->{ups_host} . ':' . $self->{ups_port} . '/' . $self->{ups_aec};
}

# internal, do not use
sub _scu {
    my $self = shift;
    my $scu  = SOMI::Dicom::Network::SCU->new();

    my ( $res, $code, $msg ) =
      $scu->open( $self->_callingAddress, $self->_calledAddress, $self->{ups_timeout}, $self->{ups_pdu_size} );

    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    ( $res, $code, $msg ) = $scu->createAssociation;
    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    # UID_UnifiedProcedureStepPushSOPClass
    ( $res, $code, $msg ) =
      $scu->addPresentationContext( '1.2.840.10008.5.1.4.34.6.1', [ '1.2.840.10008.1.2.1', '1.2.840.10008.1.2.2' ] );
    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    # UID_UnifiedProcedureStepPullSOPClass
    ( $res, $code, $msg ) =
      $scu->addPresentationContext( '1.2.840.10008.5.1.4.34.6.3', [ '1.2.840.10008.1.2.1', '1.2.840.10008.1.2.2' ] );
    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    # UID_UnifiedProcedureStepWatchSOPClass
    ( $res, $code, $msg ) =
      $scu->addPresentationContext( '1.2.840.10008.5.1.4.34.6.2', [ '1.2.840.10008.1.2.1', '1.2.840.10008.1.2.2' ] );
    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    # UID_FINDModalityWorklistInformationModel
    ( $res, $code, $msg ) =
      $scu->addPresentationContext( '1.2.840.10008.5.1.4.31', [ '1.2.840.10008.1.2.1', '1.2.840.10008.1.2.2' ] );
    if ( !$res ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    ( $res, $code, $msg ) = $scu->requestAssociation;
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;

    if ( !$res || $dimse_status != 0x0000 ) {
        $scu = undef;
        return ( undef, $code, $msg );
    }

    return ( $scu, 0, undef );
}

sub new_order {
    my $self = shift;
    my $uid  = shift;

    my $order = SOMI::Model::Order->new( $self, $uid );

    return $order;
}

sub get_order {
    my $self = shift;
    my $uid  = shift;

    my ( $scu, $res, $code, $msg );

    ( $scu, $code, $msg ) = $self->_scu;

    return ( undef, $code, $msg ) unless $scu;

    my $ups_dset = SOMI::Dicom::Dataset->new;
    $ups_dset->create;
    ( $res, $code, $msg ) = $scu->getUPS( $uid, $ups_dset );
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;

    $scu = undef;

    return ( undef, $code, $msg ) unless $res && $dimse_status == 0x0000;

    my $order = SOMI::Model::Order->new( $self, $uid, $ups_dset );

    return ( $order, 0, undef );
}

# delete order by uid
sub delete_order {
    my $self = shift;
    my $uid  = shift;

    my ( $scu, $res, $code, $msg );

    ( $scu, $code, $msg ) = $self->_scu;

    return ( 0, $code, $msg ) unless defined($scu);

    ( $res, $code, $msg ) = $scu->deleteUPS($uid);
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;

    $scu = undef;

    return ( 0, $code, $msg ) unless $res && $dimse_status == 0x0000;

    return ( 1, 0, undef );
}

# modify order by uid
# input:
#   uid - required UID for new order or set it to empty string to generate it automatically
#   dset - list of attributes and values as a subject for changing, can be SOMI::Dicom::Dataset or ref to HASH
# return:
#   bool - success/failed
sub update_order {
    my $self = shift;
    my $uid  = shift;
    my $dset = shift;

    my ( $scu, $res, $code, $msg );

    if ( !$uid ) {
        return ( 0, 0, "Instance UID is empty" );
    }

    if ( !defined($dset) ) {
        return ( 0, 0, "Dataset is empty" );
    }

    ( $scu, $code, $msg ) = $self->_scu;

    return ( 0, $code, "Failed to create UPS SCU " . ( defined($msg) ? $msg : '' ) ) unless defined($scu);

    if ( ref($dset) eq 'HASH' ) {
        my $dataset = SOMI::Dicom::Dataset->new();
        $dataset->create();
        while ( my ( $key, $value ) = each %{$dset} ) {
            $dataset->set( $key, $value );
        }
        $dset = $dataset;
    }

    ( $res, $code, $msg ) = $scu->updateUPS( $uid, $dset );
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;

    $scu = undef;

    if ( !$res ) {
        return ( 0, $code, "Failed to update Workitem: $msg" );
    }

    return ( 0, 0, "Failed to update Workitem: DIMSE Status $dimse_status" ) unless $dimse_status == 0x0000;

    return ( 1, 0, $uid );
}

# create order
# input:
#   uid - required UID for new order or set it to empty string to generate it automatically
#   dset - set of attributes and values for new order, can be SOMI::Dicom::Dataset or ref to HASH
# return:
#   (bool, string) - (success/failed, new order uid)
sub create_order {
    my $self = shift;
    my $uid  = shift;
    my $dset = shift;

    my ( $scu, $res, $code, $msg );

    if ( !defined($dset) ) {
        return ( 0, 0, "Dataset is empty" );
    }

    ( $scu, $code, $msg ) = $self->_scu;

    return ( 0, $code, "Failed to create UPS SCU " . ( defined($msg) ? $msg : '' ) ) unless defined($scu);

    if ( ref($dset) eq 'HASH' ) {
        my $dataset = SOMI::Dicom::Dataset->new();
        $dataset->create();
        while ( my ( $key, $value ) = each %{$dset} ) {
            $dataset->set( $key, $value );
        }
        $dset = $dataset;
    }

    ( $res, $code, $msg ) = $scu->createUPS( $uid, $dset );
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;
    my $lauid = $scu->getLastAffectedSOPInstanceUID;

    $scu = undef;

    if ( !$res ) {
        return ( 0, $code, "Failed to create Workitem: $msg" );
    }

    return ( 0, 0, "Failed to create Workitem: DIMSE Status $dimse_status" ) unless $dimse_status == 0x0000;

    return ( 1, 0, $lauid );
}

# find worklist order
# input:
#   dset - set of attributes and values used for search (see C-FIND), can be SOMI::Dicom::Dataset or ref to HASH
# return:
#   undef or ref to ARRAY of SOMI::Model::Order
sub find_order {
    my $self = shift;
    my $dset = shift;

    if ( !defined($dset) ) {
        $dset = SOMI::Dicom::Dataset->new();
        $dset->create();
        $dset->set( '(0010,0010)', '' );
    }
    elsif ( ref($dset) eq 'HASH' ) {
        my $dataset = SOMI::Dicom::Dataset->new();
        $dataset->create();
        while ( my ( $key, $value ) = each %{$dset} ) {
            $dataset->set( $key, $value );
        }
        $dset = $dataset;
    }

    my ( $scu, $res, $code, $msg );

    ( $scu, $code, $msg ) = $self->_scu;

    return ( undef, $code, $msg ) unless $scu;

    my $a = [];
    ( $res, $code, $msg ) = $scu->findUPS( $dset, $a );
    my ( $dimse_status, $dimse_details ) = $scu->getLastStatusCode;

    $scu = undef;

    return ( undef, $code, $msg ) unless $res && $dimse_status == 0x0000;

    my @b;
    foreach my $o ( @{$a} ) {
        my $uid = $o->getValueDef( undef, 0x0008, 0x0018 );
        if ( defined($uid) && length($uid) ) {
            push @b, SOMI::Model::Order->new( $self, $uid, $o );
        }
    }

    return ( \@b, 0, undef );
}

1;
__END__

=head1 NAME
SOMI::Model::Worklist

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
