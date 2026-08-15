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

/**
 * Класс отображения свойств входящих в DICOM исследование серий
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiUITableColumns } from "#somi/ui/table/columns.mjs";
import { SomiUIDicomFieldTableColumn } from "#somi/ui/table/dicom_column.mjs";
import { SomiUIRecordNumberTableColumn } from "#somi/ui/table/recnum_column.mjs";

class SomiStudySeriesTable extends SomiUIControl {
  // идентификатор DOM элемента для отображения таблицы
  #ctrl_id;

  // уникальный идентификатор хранилища
  #storage_uid;

  // уникальный (в пределах хранилища) идентификатор исследования
  #study_instance_uid;

  // объект DataTable
  #table;

  // класс списка колонок
  #columns;

  constructor(ctrl_id, storage_uid, study_instance_uid, options = {}) {
    super(options);
    this.#ctrl_id = ctrl_id;
    this.#study_instance_uid = study_instance_uid;
  }

  init() {
    super.init();

    // это нужно делать тут потому что в момент вызова init() гарантировано наличие ресурсов интернационализации
    this.#columns = new SomiUITableColumns(this.#ctrl_id, [
      new SomiUIRecordNumberTableColumn("#"),
      new SomiUIDicomFieldTableColumn("0008103E", somi.locale.gettext("Description")),
      new SomiUIDicomFieldTableColumn("00200011", somi.locale.gettext("Series"), { orderable: true, def_order: 'asc' } ),
      new SomiUIDicomFieldTableColumn("00080060", somi.locale.gettext("Modality")),
      new SomiUIDicomFieldTableColumn("00201209", somi.locale.gettext("Instances")),
    ]);

    this.#columns.init();

    this.#table = $(document.getElementById(this.#ctrl_id)).DataTable({
      language: somi.locale.datatable,
      autoWidth: true,
      scrollY: '200px',
      scrollCollapse: true,
      info: false,
      paging: false,
      select: false,
      searching: false,
      processing: false,
      serverSide: true,
      ajax: {
        type: "GET",
        url: this.uri,
        traditional: true,
        beforeSend: function (xhr) {
          somi.auth.beforeSend(xhr);
        },
        data: (d) => {
          let params = this.#columns.reqparams(d);
          params["offset"] = d.start;
          params["limit"] = d.length;
          return params;
        },
        dataSrc: function (json) {
          return json;
        },
        error: (xhr, error, thrown) => {
          if (xhr.status === 401) {
            somi.logout();
            return;
          }
        },
      },
      columns: this.#columns.dt_columns(),
      order: this.#columns.dt_order(),
      createdRow: (row, data, dataIndex) => {
        // формируем уникальный идентификатор записи
        row.id = this.#ctrl_id + "-" + data["0020000E"].Value[0];
      },
    });
  }

  get uri() {
    return somi.url.qidors_series(this.#storage_uid, this.#study_instance_uid);
  }
}

export { SomiStudySeriesTable };
