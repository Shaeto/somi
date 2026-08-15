/*!
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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
