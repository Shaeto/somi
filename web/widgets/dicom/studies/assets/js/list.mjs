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
 * Класс отображения списка DICOM исследований
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIDataTable } from "#somi/ui/table/storagable.mjs";
import { SomiUITableColumns } from "#somi/ui/table/columns.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiDicomField } from "#somi/dicom/field.mjs";
import { SomiUIDicomField } from "#somi/ui/dicom/field.mjs";
import { SomiUIDicomDatePlusTimeField } from "#somi/ui/dicom/field_datm.mjs";
import { SomiUIStudyRouteStatusField } from "#somi/ui/dicom/field_route_status.mjs";
import { SomiUIDicomFieldTableColumn } from "#somi/ui/table/dicom_column.mjs";
import { SomiUIDicomDatePlusTimeFieldTableColumn } from "#somi/ui/table/dicom_column_datm.mjs";
import { SomiUIRecordNumberTableColumn } from "#somi/ui/table/recnum_column.mjs";
import { SomiUIStudyRouteStatusTableColumn } from "./study_route_status_column.mjs";
import { SomiUIToolTableColumn } from "#somi/ui/table/tool_column.mjs";

class SomiStudyTable extends SomiUIDataTable {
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
            name: "somi-study-list-view-ohif",
            title: somi.locale.gettext("View study using ") + "OHIF-Viewer",
            icons: ["#ohif-viewer"],
            render: (target, row) => {
              const data = row.data();
              let StudyInstanceUID = "";
              if ("0020000D" in data) {
                StudyInstanceUID = data["0020000D"].Value[0];
              }
              if (StudyInstanceUID !== undefined && StudyInstanceUID.length) {
                const view_url = somi.url.url("ohif-viewer/viewer", { StudyInstanceUIDs: StudyInstanceUID });
                window.open(view_url);
              }
            },
          },
          {
            name: "somi-study-list-view-weasis",
            title: somi.locale.gettext("View study using ") + "Weasis-Viewer",
            icons: ["#weasis-viewer"],
            render: (target, row) => {
              const data = row.data();
              let StudyInstanceUID = "";
              if ("0020000D" in data) {
                StudyInstanceUID = data["0020000D"].Value[0];
              }
              if (StudyInstanceUID !== undefined && StudyInstanceUID.length) {
                const storage_rs_path = new URL(somi.url.dicomrs(this.storage), somi.url.base_url);
                let weasis_cmd =
                  '$dicom:rs --url="' + storage_rs_path + '" --request="studyUID=' + StudyInstanceUID + '"';

                const token = somi.auth.token;
                if (token.length) weasis_cmd += ' -H "Authorization: Bearer ' + token + '"';

                const view_url = "weasis://?" + encodeURI(weasis_cmd);

                window.open(view_url);
              }
            },
          },
          {
            name: "somi-study-list-tracking",
            title: [
              somi.locale.gettext("Show information about study tracking"),
              somi.locale.gettext("Hide information about study tracking"),
            ],
            icons: ["#monitor-waveform-left", "#monitor-waveform-right"],
            render: (target, row) => {
              const data = row.data();
              let StudyInstanceUID = "";
              if ("0020000D" in data) {
                StudyInstanceUID = data["0020000D"].Value[0];
              }
              return somi.renderWidget("somi.widgets.study.tracking", {
                id: row.node().id + "-tracking",
                storage: this.storage,
                StudyInstanceUID: StudyInstanceUID,
              });
            },
          },
          {
            name: "somi-study-list-details",
            title: [somi.locale.gettext("Show study details"), somi.locale.gettext("Hide study details")],
            icons: ["#chevron-compact-right", "#chevron-compact-down"],
            render: (target, row) => {
              const data = row.data();
              let StudyInstanceUID = "";
              if ("0020000D" in data) {
                StudyInstanceUID = data["0020000D"].Value[0];
              }
              return somi.renderWidget("somi.widgets.study.details", {
                id: row.node().id + "-details",
                storage: this.storage,
                StudyInstanceUID: StudyInstanceUID,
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
      new SomiUIDicomDatePlusTimeFieldTableColumn("00080020", "00080030", somi.locale.gettext("Study Date"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Study Date/Time"),
      }),
      new SomiUIDicomFieldTableColumn("00080061", somi.locale.gettext("Mod."), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Modality"),
      }),
      new SomiUIDicomFieldTableColumn("00080050", somi.locale.gettext("Accession"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Accession Number"),
      }),
      new SomiUIDicomFieldTableColumn("00081030", somi.locale.gettext("Description"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Study Description"),
      }),
      new SomiUIDicomFieldTableColumn("00201208", somi.locale.gettext("Instances")),
      new SomiUIDicomFieldTableColumn("7D731030", somi.locale.gettext("Received"), {
        orderable: true,
        searchable: true,
        def_order: "desc",
        description: somi.locale.gettext("Study arrival date and time"),
      }),
      new SomiUIStudyRouteStatusTableColumn("7D731033", somi.locale.gettext("Routed"), {
        orderable: true,
        searchable: true,
        description: somi.locale.gettext("Study Routing Status"),
      }),
    ]);
  }

  rowId(data) {
    // уникальный идентификатор строки DataTables доступный по api().row(...).id()
    // также присваивается DOM элементу TR
    return this.table_id + "-" + data["0020000D"].Value[0];
  }

  ajax() {
    return {
      type: "GET",
      // url: this.url,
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
          somi.logout();
          return;
        }
      },
    };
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
                title: somi.locale.gettext("Study Date"),
                render: function (entry) {
                  return new SomiUIDicomDatePlusTimeField(
                    new SomiDicomField(entry["00080020"]),
                    new SomiDicomField(entry["00080030"]),
                  ).render(0, somi.locale);
                },
              },
              {
                title: somi.locale.gettext("Study ID"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00200010"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("Description"),
                render: function (entry) {
                  return new SomiUIDicomField(new SomiDicomField(entry["00081030"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
                },
              },
              {
                title: somi.locale.gettext("Routed"),
                render: function (entry) {
                  return new SomiUIStudyRouteStatusField(new SomiDicomField(entry["7D731033"])).render(
                    SomiUIDicomField.ALL_VALUES,
                    somi.locale,
                  );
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
            // пользователь подтвердил действие, начинаем удаление исследований
            for (let i = 0; i < entries.length; i++) {
              const study_uid = new SomiDicomField(entries[i]["0020000D"]).value(0);
              if (this.#remove_study(this.storage, study_uid)) {
                removed = removed + 1;
              }
            }
          }
          // подтверждаем завершение операции, уведомляем о количестве удаленных исследований
          resolve(removed);
        });
    });
  }

  // отправка заявки на удаление исследования
  // ожидает завершения, возвращает статус исполнения
  async #remove_study(storage_name, study_uid) {
    let status = true;
    try {
      let req = {
        method: "DELETE",
        url: somi.url.delow(storage_name, study_uid),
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
          if (error.status === 401) somi.logout();
        });

      status = false;
    }
    return status;
  }

  get url() {
    return somi.url.qidors_studies(this.storage);
  }
}

export { SomiStudyTable };
