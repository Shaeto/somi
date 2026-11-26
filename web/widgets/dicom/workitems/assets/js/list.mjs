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
 * Класс отображения списка DICOM заказов (Worklist)
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIDataTable } from "#somi/ui/table/storagable.mjs";
import { SomiUITableColumns } from "#somi/ui/table/columns.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiDicomField } from "#somi/dicom/field.mjs";
import { SomiUIDicomFieldTableColumn } from "#somi/ui/table/dicom_column.mjs";
import { SomiUIDicomDatePlusTimeFieldTableColumn } from "#somi/ui/table/dicom_column_datm.mjs";
import { SomiUIRecordNumberTableColumn } from "#somi/ui/table/recnum_column.mjs";
import { SomiUIToolTableColumn } from "#somi/ui/table/tool_column.mjs";

class SomiWorkitemTable extends SomiUIDataTable {
  constructor(table_id, storage_name, options = {}) {
    super(table_id, storage_name, options);
    this.option("serverSide", true);
  }

  init() {
    super.init();
  }

  init_columns() {
    return new SomiUITableColumns(this.table_id, [
      new SomiUIRecordNumberTableColumn("#"),
      new SomiUIToolTableColumn(
        undefined,
        [
          {
            name: "somi-worklist-details",
            title: [somi.locale.gettext("Show order details"), somi.locale.gettext("Hide order details")],
            icons: ["#chevron-compact-right", "#chevron-compact-down"],
            render: (target, row) => {
              const data = row.data();
              let uid = "";
              if ("0020000D" in data) {
                uid = data["0020000D"].Value[0];
              }
              return somi.renderWidget("somi.widgets.workitem.details", {
                id: row.node().id + "-details",
                storage: this.storage,
                WorkitemInstanceUID: uid,
              });
            },
          },
        ],
        {},
      ),
      new SomiUIDicomFieldTableColumn("00100010", somi.locale.gettext("Patient Name"), {
        orderable: true,
        searchable: true,
      }),
      new SomiUIDicomFieldTableColumn("00100020", somi.locale.gettext("MRN"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Medical Record Number"),
      }),
      new SomiUIDicomFieldTableColumn("00100030", somi.locale.gettext("DOB"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Date Of Birth"),
      }),
      new SomiUIDicomFieldTableColumn("00080050", somi.locale.gettext("Accession"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Accession Number"),
      }),
      new SomiUIDicomFieldTableColumn("00400100[0].00400001", somi.locale.gettext("AE"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Application Entity Title"),
      }),
      new SomiUIDicomDatePlusTimeFieldTableColumn(
        "00400100[0].00400002",
        "00400100[0].00400003",
        somi.locale.gettext("Procedure Date"),
        {
          orderable: true,
          searchable: true,
        },
      ),
    ]);
  }

  ajax() {
    return {
      type: "GET",
      url: this.uri,
      traditional: true,
      beforeSend: function (xhr) {
        somi.auth.beforeSend(xhr);
      },
      data: (d) => {
        let params = this.columns.reqparams(d);
        params["offset"] = d.start;
        params["limit"] = d.length;
        return params;
      },
      dataSrc: {
        data: function (json) {
          return json;
        },
        recordsTotal: (json) => {
          let info = this.table.page.info();
          let recordsTotal = info.page * info.length + json.length;

          let recordsMatched = 0;

          if (json.length) {
            const nmsf = json[0]["7D731020"];
            if (nmsf) {
              const num_matches_studies = new SomiDicomField(nmsf).value(0, recordsTotal);
              recordsMatched = num_matches_studies + 1;
            }
          }
          if (recordsMatched >= info.length) recordsTotal += 1;

          return recordsTotal;
        },
        recordsFiltered: (json) => {
          let info = this.table.page.info();
          let recordsTotal = info.page * info.length + json.length;

          let recordsMatched = 0;

          if (json.length) {
            const nmsf = json[0]["7D731020"];
            if (nmsf) {
              const num_matches_studies = new SomiDicomField(nmsf).value(0, recordsTotal);
              recordsMatched = num_matches_studies + 1;
            }
          }
          if (recordsMatched >= info.length) recordsTotal += 1;

          return recordsTotal;
        },
      },
      error: (xhr, error, thrown) => {
        if (xhr.status === 401) {
          somi.unauthorized();
          return;
        }
      },
    };
  }

  rowId(data) {
    return this.table_id + "-" + data["0020000D"].Value[0];
  }

  /// функция удаления выбранных записей с подтверждением пользователем
  remove(entries) {
    // обещаем сообщить вызывающему когда операция завершится
    return new Promise((resolve) => {
      somi.notification
        .show({
          titleIcon: "exclamation-triangle",
          title: somi.locale.gettext("Confirm deletion"),
          btn1_text: somi.locale.gettext("Delete"),
          btn2_text: somi.locale.gettext("Cancel"),
          table: {
            columns: [
              {
                title: somi.locale.gettext("Patient Name"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00100010"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("MRN"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00100020"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("DOB"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00100030"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("Accession"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00080050"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("AE"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00400100[0].00400001"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("Procedure Date"),
                render: function (entry) {
                  return new SomiUIDicomDatePlusTimeField(
                    new SomiDicomField(entry["00400100[0].00400002"]),
                    new SomiDicomField(entry["00400100[0].00400003"]),
                  ).render(SomiUIDicomField.ALL_VALUES, somi.locale);
                },
              },
            ],
            data: entries,
          },
        })
        .then((primary_pressed) => {
          // окно уведомления прислало результат обработки вопроса пользователем
          let removed = 0;
          if (primary_pressed) {
            // пользователь подтвердил действие, начинаем удаление заказов
            for (let i = 0; i < entries.length; i++) {
              const uid = new SomiDicomField(entries[i]["0020000D"]).value(0);
              if (this.#remove_workitem(this.storage, uid)) {
                removed = removed + 1;
              }
            }
          }
          // подтверждаем завершение операции, уведомляем о количестве удаленных заказов
          resolve(removed);
        });
    });
  }

  // отправка заявки на удаление заказа
  // ожидает завершения, возвращает статус исполнения
  async #remove_workitem(storage_uid, workitem_uid) {
    let status = true;
    try {
      let req = {
        method: "DELETE",
        url: somi.url.workitems(storage_uid, workitem_uid),
      };

      await somi.request(req);
    } catch (error) {
      let message;
      if ("response" in error) {
        message = somi.locale.gettext(error.response["message"]);
        if ("details" in error.response) {
          message += ". " + somi.locale.gettext(error.response["details"]);
        }
      } else message = error;

      await somi.notification
        .show({
          titleIcon: "exclamation-triangle",
          title: somi.locale.gettext("Removing error"),
          btn1_text: somi.locale.gettext("OK"),
          body: message,
        })
        .then((resolved) => {
          if (error.status === 401) somi.unauthorized();
        });

      status = false;
    }
    return status;
  }

  get url() {
    return somi.url.workitems(this.storage);
  }
}

export { SomiWorkitemTable };
