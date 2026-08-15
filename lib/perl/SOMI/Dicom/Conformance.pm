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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
