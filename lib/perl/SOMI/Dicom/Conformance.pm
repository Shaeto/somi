package SOMI::Dicom::Conformance;

use strict;
use warnings;

use SOMI::Dicom::UID;
use SOMI::Dicom::UID::List;

# класс предоставляющий описание возможностей продукта в части DICOM стандарта
# основное предназначение данного модуля - предоставлять информацию для UI приложения

#### Class Methods ####

sub new {
    my $class = shift;

    my $self = {};

    bless $self, ref $class || $class;
    return $self;
}

# дерево классов и синтаксисов передачи данных поддерживаемых СОМИ SCP
sub scp_classes {
    my $self = shift;

    my $service_xfer = [
        SOMI::Dicom::UID::UID_LittleEndianExplicitTransferSyntax, SOMI::Dicom::UID::UID_BigEndianExplicitTransferSyntax,
        SOMI::Dicom::UID::UID_LittleEndianImplicitTransferSyntax
    ];

    my $storage_xfer = [];
    foreach (@SOMI::Dicom::UID::List::TransferSyntax) {
        push @$storage_xfer, $_;
    }

    my %classes;

    foreach (@SOMI::Dicom::UID::List::PatientStorage) {
        $classes{$_} = $storage_xfer;
    }

    # Verification
    $classes{SOMI::Dicom::UID::UID_VerificationSOPClass} = $service_xfer;

    # Query and Retrieve
    $classes{SOMI::Dicom::UID::UID_FINDModalityWorklistInformationModel}                      = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_FINDPatientRootQueryRetrieveInformationModel}              = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_FINDStudyRootQueryRetrieveInformationModel}                = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_GETPatientRootQueryRetrieveInformationModel}               = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_GETStudyRootQueryRetrieveInformationModel}                 = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_MOVEPatientRootQueryRetrieveInformationModel}              = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_MOVEStudyRootQueryRetrieveInformationModel}                = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_FINDGeneralPurposeWorklistInformationModel}        = $service_xfer;

    # Commitment
    $classes{SOMI::Dicom::UID::UID_StorageCommitmentPushModelSOPClass} = $service_xfer;

    # General Purpose Worklist
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass} = $service_xfer;

    # MPPS
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepNotificationSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepRetrieveSOPClass}     = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepSOPClass}             = $service_xfer;

    # UPS
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepPushSOPClass}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepPullSOPClass}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepWatchSOPClass} = $service_xfer;

    return \%classes;
}

# дерево классов и синтаксисов передачи данных поддерживаемых СОМИ SCU
sub scu_classes {
    my $self = shift;

    my $service_xfer = [
        SOMI::Dicom::UID::UID_LittleEndianExplicitTransferSyntax, SOMI::Dicom::UID::UID_BigEndianExplicitTransferSyntax,
        SOMI::Dicom::UID::UID_LittleEndianImplicitTransferSyntax
    ];

    my $storage_xfer = [];
    foreach (@SOMI::Dicom::UID::List::TransferSyntax) {
        push @$storage_xfer, $_;
    }

    my %classes;

    foreach (@SOMI::Dicom::UID::List::PatientStorage) {
        $classes{$_} = $storage_xfer;
    }

    # Verification
    $classes{SOMI::Dicom::UID::UID_VerificationSOPClass} = $service_xfer;

    # Query and Retrieve
    $classes{SOMI::Dicom::UID::UID_FINDModalityWorklistInformationModel}                      = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_FINDPatientRootQueryRetrieveInformationModel}              = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_FINDStudyRootQueryRetrieveInformationModel}                = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_GETPatientRootQueryRetrieveInformationModel}               = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_GETStudyRootQueryRetrieveInformationModel}                 = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_MOVEPatientRootQueryRetrieveInformationModel}              = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_MOVEStudyRootQueryRetrieveInformationModel}                = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_FINDGeneralPurposeWorklistInformationModel}        = $service_xfer;

    # Commitment
    $classes{SOMI::Dicom::UID::UID_StorageCommitmentPushModelSOPClass} = $service_xfer;

    # General Purpose Worklist
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass} = $service_xfer;

    # MPPS
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepNotificationSOPClass} = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepRetrieveSOPClass}     = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_ModalityPerformedProcedureStepSOPClass}             = $service_xfer;

    # UPS
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepPushSOPClass}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepPullSOPClass}  = $service_xfer;
    $classes{SOMI::Dicom::UID::UID_UnifiedProcedureStepWatchSOPClass} = $service_xfer;

    return \%classes;
}

1;
__END__

=head1 NAME
SOMI::Dicom::Conformance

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
