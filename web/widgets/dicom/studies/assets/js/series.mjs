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
            somi.unauthorized();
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
