/*!
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program. If not, see <https://gnu.org>.
 */

// класс предоставляющий описание возможностей продукта в части DICOM стандарта
// основное предназначение данного модуля - предоставлять информацию для UI приложения

import * as uids from "./uids.mjs";
import * as list from "./uid/list.mjs";
import { SomiTransferSyntax, SomiAbstractSyntax, SomiSyntaxConfiguration } from "./syntaxconf.mjs";

class SomiDicomConformance extends SomiSyntaxConfiguration {
  constructor(obj) {
    super(obj);
  }

  // вычисление является ли переданный список syntaxes для класса полностью совпадающим с тем что есть в conformance
  same(abstract_syntax) {
    const my_class = this.get(abstract_syntax.uid);

    if (my_class === undefined) return false;

    if (my_class.length !== abstract_syntax.length) return false;

    for (let i = 0; i < my_class.length; i++) {
      if (my_class.get(i).uid !== abstract_syntax.get(i).uid || my_class.get(i).enabled !== abstract_syntax.get(i).enabled)
        return false;
    }
    return true;
  }
}

// дерево классов и синтаксисов передачи данных поддерживаемых СОМИ SCU
class SomiDicomConformanceSCU extends SomiDicomConformance {
  constructor() {
    const service_xfer = [
      uids.LittleEndianExplicitTransferSyntax,
      uids.BigEndianExplicitTransferSyntax,
      uids.LittleEndianImplicitTransferSyntax,
    ];

    let storage_xfer = [];
    for (const x of list.TransferSyntax) {
      storage_xfer.push(x);
    }

    let classes = {};
    for (const c of list.PatientStorage) {
      classes[c] = storage_xfer;
    }

    // Verification
    classes[uids.VerificationSOPClass] = service_xfer;

    // Query and Retrieve
    classes[uids.FINDModalityWorklistInformationModel] = service_xfer;
    classes[uids.FINDPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.FINDStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.GETPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.GETStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.MOVEPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.MOVEStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_FINDGeneralPurposeWorklistInformationModel] = service_xfer;

    // Commitment
    classes[uids.StorageCommitmentPushModelSOPClass] = service_xfer;

    // General Purpose Worklist
    classes[uids.RETIRED_GeneralPurposeScheduledProcedureStepSOPClass] = service_xfer;
    classes[uids.RETIRED_GeneralPurposePerformedProcedureStepSOPClass] = service_xfer;
    classes[uids.RETIRED_GeneralPurposeWorklistManagementMetaSOPClass] = service_xfer;

    // MPPS
    classes[uids.ModalityPerformedProcedureStepNotificationSOPClass] = service_xfer;
    classes[uids.ModalityPerformedProcedureStepRetrieveSOPClass] = service_xfer;
    classes[uids.ModalityPerformedProcedureStepSOPClass] = service_xfer;

    // UPS
    classes[uids.UnifiedProcedureStepPushSOPClass] = service_xfer;
    classes[uids.UnifiedProcedureStepPullSOPClass] = service_xfer;
    classes[uids.UnifiedProcedureStepWatchSOPClass] = service_xfer;

    super(classes);
  }
}

// дерево классов и синтаксисов передачи данных поддерживаемых СОМИ SCP
class SomiDicomConformanceSCP extends SomiDicomConformance {
  constructor() {
    const service_xfer = [
      uids.LittleEndianExplicitTransferSyntax,
      uids.BigEndianExplicitTransferSyntax,
      uids.LittleEndianImplicitTransferSyntax,
    ];

    let storage_xfer = [];
    for (const x of list.TransferSyntax) {
      storage_xfer.push(x);
    }

    let classes = {};
    for (const c of list.PatientStorage) {
      classes[c] = storage_xfer;
    }

    // Verification
    classes[uids.VerificationSOPClass] = service_xfer;

    // Query and Retrieve
    classes[uids.FINDModalityWorklistInformationModel] = service_xfer;
    classes[uids.FINDPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.FINDStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.GETPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.GETStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.MOVEPatientRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel] = service_xfer;
    classes[uids.MOVEStudyRootQueryRetrieveInformationModel] = service_xfer;
    classes[uids.RETIRED_FINDGeneralPurposeWorklistInformationModel] = service_xfer;

    // Commitment
    classes[uids.StorageCommitmentPushModelSOPClass] = service_xfer;

    // General Purpose Worklist
    classes[uids.RETIRED_GeneralPurposeScheduledProcedureStepSOPClass] = service_xfer;
    classes[uids.RETIRED_GeneralPurposePerformedProcedureStepSOPClass] = service_xfer;
    classes[uids.RETIRED_GeneralPurposeWorklistManagementMetaSOPClass] = service_xfer;

    // MPPS
    classes[uids.ModalityPerformedProcedureStepNotificationSOPClass] = service_xfer;
    classes[uids.ModalityPerformedProcedureStepRetrieveSOPClass] = service_xfer;
    classes[uids.ModalityPerformedProcedureStepSOPClass] = service_xfer;

    // UPS
    classes[uids.UnifiedProcedureStepPushSOPClass] = service_xfer;
    classes[uids.UnifiedProcedureStepPullSOPClass] = service_xfer;
    classes[uids.UnifiedProcedureStepWatchSOPClass] = service_xfer;

    super(classes);
  }
}

export { SomiDicomConformanceSCU, SomiDicomConformanceSCP };
