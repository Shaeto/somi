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
 * Класс отображения информации отслеживания состояний исследования
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiViewType, SomiViewUnit, SomiViewStatus } from "#somi/view.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiUIChartTraffic } from "#somi/ui/chart/traffic.mjs";
import {
  SomiUINumberTableColumn,
  SomiUIStringTableColumn,
  SomiUITimestampMsTableColumn,
  SomiUIDataRateTableColumn,
  SomiUIDataSizeTableColumn,
} from "#somi/ui/table/column.mjs";
import { SomiUIToolTableColumn } from "#somi/ui/table/tool_column.mjs";
import { SomiUITableColumns } from "#somi/ui/table/columns.mjs";
import { SomiUIUtils } from "#somi/ui/util.mjs";
import { SomiDicomAddress } from "#somi/dicom/address.mjs";

import * as uidprops from "#somi/dicom/uid/prop.mjs";

class SomiStudyTrackingInfo extends SomiUIControl {
  // идентификатор DOM элемента для отображения
  #ctrl_id;

  // уникальный идентификатор хранилища
  #storage_name;

  // уникальный (в пределах хранилища) идентификатор исследования
  #study_instance_uid;

  // карта серий по UID
  #series_by_uid;

  // карта соединений по CID ключу
  #connection_by_cid;

  // диаграмма передачи данных исследования
  #transfer_chart;

  // таблица списка объектов
  #in_obj_table_id;
  #in_obj_columns;
  #in_obj_table;

  // таблица списка источников данных
  #ds_table_id;
  #ds_columns;
  #ds_table;

  // таблица списка соединений
  #cs_table_id;
  #cs_columns;
  #cs_table;

  constructor(ctrl_id, storage_uid, study_instance_uid, options = {}) {
    super(options);
    this.#ctrl_id = ctrl_id;
    this.#storage_name = storage_uid;
    this.#study_instance_uid = study_instance_uid;
    this.#transfer_chart = new SomiUIChartTraffic(1000, 250, { id: this.#chart_id("transfer") });
  }

  init() {
    super.init();
    {
      // инициализация таблицы списка объектов
      this.#in_obj_table_id = this.#detail_id("objects");
      const columns = new SomiUITableColumns(this.#in_obj_table_id, [
        new SomiUIToolTableColumn(
          undefined,
          [
            {
              name: "somi-study-tracking-column-tool-details",
              title: [
                somi.locale.gettext("Show object tracking details"),
                somi.locale.gettext("Hide object tracking details"),
              ],
              icons: ["#chevron-compact-right", "#chevron-compact-down"],
              render: (target, row) => {
                const data = row.data();
                return this.#render_object_details(data);
              },
            },
          ],
          {},
        ),
        new SomiUIStringTableColumn("uid", somi.locale.gettext("UID"), {
          description: somi.locale.gettext("SOP Instance UID"),
          searchable: true,
          orderable: true,
        }),
        new SomiUIStringTableColumn("cid", somi.locale.gettext("CID"), {
          description: somi.locale.gettext("Connection Identifier"),
          orderable: true,
          searchable: true,
          value: function (obj) {
            return obj.versions[0].cid;
          },
        }),
        new SomiUITimestampMsTableColumn("t2", somi.locale.gettext("Received"), {
          description: somi.locale.gettext("Received date"),
          orderable: true,
          def_order: "asc",
          value: function (obj) {
            return obj.versions[0].t2;
          },
        }),
        new SomiUIStringTableColumn("xfr", somi.locale.gettext("Syntax"), {
          description: somi.locale.gettext("SOP Transfer Syntax UID"),
          orderable: true,
          searchable: true,
          value: function (obj) {
            return obj.versions[0].xfr;
          },
        }),
        new SomiUIStringTableColumn("sop", somi.locale.gettext("Class"), {
          description: somi.locale.gettext("SOP Class UID"),
          orderable: true,
          searchable: true,
          value: function (obj) {
            return obj.versions[0].sop;
          },
        }),
        new SomiUIDataSizeTableColumn("s1", somi.locale.gettext("Size"), {
          description: somi.locale.gettext("Object Size"),
          orderable: true,
          value: function (obj) {
            return obj.versions[0].s1;
          },
        }),
        new SomiUINumberTableColumn("dups", somi.locale.gettext("Dups."), {
          description: somi.locale.gettext("Number of an object duplicates"),
          orderable: true,
          searchable: true,
          search: {
            select: {
              options: [
                {
                  value: "",
                  text: somi.locale.gettext("all"),
                },
                {
                  value: 0,
                  text: somi.locale.gettext("no dups"),
                },
                {
                  value: 1,
                  text: somi.locale.gettext("has dups"),
                },
              ],
            },
            filter: function (searchInput, value, data) {
              if (searchInput.length === 0) return true;
              if (searchInput == "0") return data.versions.length === 1;
              return data.versions.length > 1;
            },
          },
          value: function (obj) {
            return obj.versions.length ? obj.versions.length : null;
          },
        }),
      ]);
      columns.init();

      this.#in_obj_columns = columns;
      this.#in_obj_table = $(document.getElementById(this.#in_obj_table_id)).DataTable({
        language: somi.locale.datatable,
        autoWidth: true,
        paging: true,
        info: true,
        select: true,
        searching: true,
        layout: {
          topStart: {
            buttons: [
              {
                className: "btn-sm",
                name: "reset_search",
                text:
                  '<svg class="bi"><title>' +
                  SomiUIUtils.encodeHTMLEntities(somi.locale.gettext("Clear")) +
                  '</title><use href="#x" width="100%" height="100%"></use></svg>',
                enabled: false,
                action: (e, dt, node, config) => {
                  this.#in_obj_columns.reset_search(this.#in_obj_table);
                  this.#in_obj_table.draw();
                },
              },
              {
                className: "btn-sm",
                name: "search",
                text:
                  '<svg class="bi"><title>' +
                  SomiUIUtils.encodeHTMLEntities(somi.locale.gettext("Search")) +
                  '</title><use href="#search" width="100%" height="100%"></use></svg>',
                enabled: true,
                action: (e, dt, node, config) => {
                  this.#in_obj_columns.search(this.#in_obj_table);
                  this.#in_obj_table.draw();
                },
              },
            ],
          },
          topEnd: "info",
          bottomStart: "pageLength",
          bottomEnd: "paging",
        },
        rowId: (data) => {
          return this.#in_obj_table_id + "-" + data.uid;
        },
        columns: this.#in_obj_columns.dt_columns(),
        order: this.#in_obj_columns.dt_order(),
        initComplete: function (settings, json) {
          columns.initComplete(this.api());
        },
      });

      // реакция на окончание поиска
      this.#in_obj_table.on("search.dt", () => {
        // проверяем нужно ли разрешить кнопку сброса результатов поиска
        let num_active_search_cols = 0;
        this.#in_obj_table.columns().every(function () {
          let column = this;
          const term = column.search();
          if (term.length) num_active_search_cols++;
        });
        this.#in_obj_table.button("reset_search:name").enable(num_active_search_cols !== 0);
      });
    }

    {
      // инициализация таблицы списка источников данных
      this.#ds_table_id = this.#detail_id("sources");
      const columns = new SomiUITableColumns(this.#ds_table_id, [
        new SomiUIStringTableColumn("address", somi.locale.gettext("Address"), { orderable: true }),
        new SomiUITimestampMsTableColumn("begin", somi.locale.gettext("Begin"), {
          description: somi.locale.gettext("Date of first connection"),
          orderable: true,
          def_order: "desc",
        }),
        new SomiUITimestampMsTableColumn("finish", somi.locale.gettext("Finish"), {
          description: somi.locale.gettext("Date of last connection"),
          orderable: true,
        }),
        new SomiUINumberTableColumn("noc", somi.locale.gettext("Conns"), {
          description: somi.locale.gettext("Number of connections"),
          orderable: true,
        }),
        new SomiUINumberTableColumn("_in_noo", somi.locale.gettext("Objs"), {
          description: somi.locale.gettext("Number of objects"),
          orderable: true,
        }),
        new SomiUIDataSizeTableColumn("_in_size", somi.locale.gettext("Data Size"), {
          orderable: true,
        }),
        new SomiUIDataRateTableColumn("_in_speed", somi.locale.gettext("Data Rate"), {
          description: somi.locale.gettext("Data transfer rate"),
          orderable: true,
        }),
      ]);
      columns.init();

      this.#ds_columns = columns;
      this.#ds_table = $(document.getElementById(this.#ds_table_id)).DataTable({
        language: somi.locale.datatable,
        autoWidth: true,
        paging: false,
        info: false,
        select: true,
        searching: false,
        rowId: (data) => {
          return this.#ds_table_id + "-" + data.address;
        },
        columns: this.#ds_columns.dt_columns(),
        order: this.#ds_columns.dt_order(),
        initComplete: function (settings, json) {
          columns.initComplete(this.api());
        },
      });
    }

    {
      // инициализация таблицы списка сетевых соединений
      this.#cs_table_id = this.#detail_id("connections");
      const columns = new SomiUITableColumns(this.#cs_table_id, [
        new SomiUIToolTableColumn(
          undefined,
          [
            {
              name: "somi-study-tracking-column-tool-logs",
              title: [somi.locale.gettext("Show connection logs"), somi.locale.gettext("Hide connection logs")],
              icons: ["#list-columns"],
              header: (row) => {
                const data = row.data();
                const e = document.createElement("span");
                e.textContent = somi.locale.gettext("List of log messages related to connection: ") + data.cid;
                return e;
              },
              render: (target, row) => {
                const data = row.data();
                const cid = data.cid;
                return somi.renderWidget("somi.widgets.logs.history", {
                  id: row.node().id + "-logs",
                  cid: cid,
                  // это абсолютно необходимо в условиях нагруженной системы
                  // нужно уточнить методику расширение временного окна
                  start_time: (BigInt(data.t1) - 1000n).toString(),
                  end_time: (BigInt(data.t2) + 1000n).toString(),
                  severity: "debug",
                });
              },
            },
          ],
          {},
        ),
        new SomiUIStringTableColumn("_type", somi.locale.gettext("Type"), {
          description: somi.locale.gettext("Connection type"),
          orderable: true,
          searchable: true,
          search: {
            select: {
              options: [
                {
                  value: "",
                  text: somi.locale.gettext("all"),
                },
                {
                  value: 0,
                  text: somi.locale.gettext("ingoing"),
                },
                {
                  value: 1,
                  text: somi.locale.gettext("outgoing"),
                },
              ],
            },
            filter: function (searchInput, value, data) {
              if (searchInput.length === 0) return true;
              if (searchInput == "0") return data._type && data._type === "in";
              return data._type && data._type === "out";
            },
          },
          value: function (data) {
            if (data["_type"] && data["_type"] === "in") return somi.locale.gettext("ingoing");
            if (data["_type"] && data["_type"] === "out") return somi.locale.gettext("outgoing");
            return null;
          },
        }),
        new SomiUIStringTableColumn("cid", somi.locale.gettext("CID"), {
          description: somi.locale.gettext("Connection identifier"),
          orderable: true,
          searchable: true,
        }),
        new SomiUIStringTableColumn("caller", somi.locale.gettext("Caller"), { orderable: true, searchable: true }),
        new SomiUIStringTableColumn("callee", somi.locale.gettext("Callee"), { orderable: true, searchable: true }),
        new SomiUITimestampMsTableColumn("t1", somi.locale.gettext("Begin"), {
          description: somi.locale.gettext("The beginning date of an event"),
          orderable: true,
          def_order: "desc",
        }),
        new SomiUITimestampMsTableColumn("t2", somi.locale.gettext("Finish"), {
          description: somi.locale.gettext("The finishing date of an event"),
          orderable: true,
        }),
        new SomiUINumberTableColumn("noo", somi.locale.gettext("Objs"), {
          description: somi.locale.gettext("Number of objects"),
          orderable: true,
          value: function (data) {
            if (data["_type"] && data["_type"] === "in") return data["_in_noo"];
            if (data["_type"] && data["_type"] === "out") return data["_out_noo"];
            return null;
          },
        }),
        new SomiUIDataSizeTableColumn("size", somi.locale.gettext("Data Size"), {
          orderable: true,
          value: function (data) {
            if (data["_type"] && data["_type"] === "in") return data["_in_size"];
            if (data["_type"] && data["_type"] === "out") return data["_out_size"];
            return null;
          },
        }),
      ]);
      columns.init();

      this.#cs_columns = columns;
      this.#cs_table = $(document.getElementById(this.#cs_table_id)).DataTable({
        language: somi.locale.datatable,
        autoWidth: true,
        paging: true,
        info: true,
        select: true,
        searching: true,
        layout: {
          topStart: {
            buttons: [
              {
                className: "btn-sm",
                name: "reset_search",
                text:
                  '<svg class="bi"><title>' +
                  SomiUIUtils.encodeHTMLEntities(somi.locale.gettext("Clear")) +
                  '</title><use href="#x" width="100%" height="100%"></use></svg>',
                enabled: false,
                action: (e, dt, node, config) => {
                  this.#cs_columns.reset_search(this.#cs_table);
                  this.#cs_table.draw();
                },
              },
              {
                className: "btn-sm",
                name: "search",
                text:
                  '<svg class="bi"><title>' +
                  SomiUIUtils.encodeHTMLEntities(somi.locale.gettext("Search")) +
                  '</title><use href="#search" width="100%" height="100%"></use></svg>',
                enabled: true,
                action: (e, dt, node, config) => {
                  this.#cs_columns.search(this.#cs_table);
                  this.#cs_table.draw();
                },
              },
            ],
          },
          topEnd: "info",
          bottomStart: "pageLength",
          bottomEnd: "paging",
        },
        rowId: (data) => {
          return this.#cs_table_id + "-" + data.cid;
        },
        columns: this.#cs_columns.dt_columns(),
        order: this.#cs_columns.dt_order(),
        initComplete: function (settings, json) {
          columns.initComplete(this.api());
          const nav = this.api().table().footer().querySelector(".pagination");
          if (nav) {
            nav.classList.add("pagination-sm");
          }
        },
      });

      // реакция на окончание поиска
      this.#cs_table.on("search.dt", () => {
        // проверяем нужно ли разрешить кнопку сброса результатов поиска
        let num_active_search_cols = 0;
        this.#cs_table.columns().every(function () {
          let column = this;
          const term = column.search();
          if (term.length) num_active_search_cols++;
        });
        this.#cs_table.button("reset_search:name").enable(num_active_search_cols !== 0);
      });
    }

    {
      // создаём диаграмму передачи данных исследования
      this.#transfer_chart.init(somi.locale);
      const transfer_div = document.createElement("div");
      transfer_div.className = "w-100";
      transfer_div.replaceChildren(this.#transfer_chart.node());
      document.getElementById(this.#chart_id("transfer-container")).replaceChildren(transfer_div);
    }
  }

  // получаем/запрашиваем данные
  next(value) {
    if (value !== undefined) {
      super.next(value);
      this.#update(value);
    } else {
      if (this.inprogress) return;

      let req = {
        method: "GET",
        url: this.url,
      };

      somi.request(req).then(
        (data) => {
          const response = JSON.parse(data);
          super.next(response);
          this.#update(response);
        },
        (error) => {
          this.error(error);
        },
      );
    }
  }

  #update(tracking) {
    // заполняем поля с базовой информациией об исследовании
    SomiUIUtil.set(this.#detail_id("storage-name"), this.#storage_name);
    SomiUIUtil.set(this.#detail_id("study-uid"), this.#study_instance_uid);
    SomiUIUtil.set(this.#detail_id("study-id"), tracking.study.id);
    SomiUIUtil.set(this.#detail_id("study-accnum"), tracking.study.accnum);
    SomiUIUtil.set(this.#detail_id("study-created"), SomiViewUnit.datetime(tracking.state.created, somi.locale));
    SomiUIUtil.set(this.#detail_id("study-modified"), SomiViewUnit.datetime(tracking.state.modified, somi.locale));
    SomiUIUtil.set(this.#detail_id("study-completed"), SomiViewStatus.completed(tracking.state.completed, somi.locale));
    SomiUIUtil.set(this.#detail_id("study-onhold"), SomiViewStatus.onhold(tracking.state.onhold, somi.locale));
    SomiUIUtil.set(this.#detail_id("study-routed"), SomiViewStatus.routed(tracking.state.routed, somi.locale));
    SomiUIUtil.set(this.#detail_id("study-numseries"), tracking.state.num_series);
    SomiUIUtil.set(this.#detail_id("study-numobjects"), tracking.state.num_objects);
    SomiUIUtil.set(this.#detail_id("study-size"), SomiViewUnit.datasize(tracking.state.dicom_size, somi.locale));

    /* подготавливаем данные для табличного отображения
     */
    this.#series_by_uid = new Map();
    this.#connection_by_cid = new Map();

    // создаём карту соединений по CID
    for (const c of tracking.connections) {
      this.#connection_by_cid.set(c.cid, c);
    }

    // создаём карту серий по UID
    for (const serie of tracking.series) {
      this.#series_by_uid.set(serie.uid, serie);
    }

    // собираем данные из списка полученных объектов для списков источников и соединений
    const data_sources_map = new Map();
    for (const o of tracking.objects) {
      for (const v of o.versions) {
        const conn = this.#connection_by_cid.get(v.cid);
        if (conn === undefined) continue;
        conn["_type"] = "in";
        if (!("_in_noo" in conn)) {
          conn["_in_noo"] = 1;
          conn["_in_size"] = v.s1;
        } else {
          conn["_in_noo"]++;
          conn["_in_size"] += v.s1;
        }
        const caller_noport = new SomiDicomAddress(conn.caller).toString({ port: false });
        if (!data_sources_map.has(caller_noport)) {
          data_sources_map.set(caller_noport, {
            address: caller_noport,
            cids: { [v.cid]: 1 },
            begin: BigInt(v.t1),
            finish: BigInt(v.t2),
            _in_time: BigInt(v.t2) - BigInt(v.t1) + 1n,
            _in_size: BigInt(v.s1),
            noc: 1,
            _in_noo: 1,
            _in_speed: null,
          });
        } else {
          const ds = data_sources_map.get(caller_noport);
          const begin = BigInt(v.t1);
          const finish = BigInt(v.t2);
          if (ds.begin > begin) ds.begin = begin;
          if (ds.finish < finish) ds.finish = finish;
          ds._in_time += finish - begin + 1n;
          ds._in_size += BigInt(v.s1);
          if (!(v.cid in ds.cids)) {
            ds.cids[v.cid] = 1;
            ds.noc++;
          }
          ds._in_noo++;
        }
      }
    }

    // компонуем их в массив
    const data_sources = [];
    for (const key of data_sources_map.keys()) {
      const ds = data_sources_map.get(key);
      ds._in_speed = Number(1000n * (ds._in_size / ds._in_time));
      data_sources.push(ds);
    }

    {
      // формируем текстовый список по времени
      let s = "";
      for (const ds of data_sources.sort((a, b) => {
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
      })) {
        if (s.length) s += ", ";
        s += ds.address;
      }
      SomiUIUtil.set(this.#detail_id("sources"), s);
    }

    // заполняем таблицу объектов
    this.#in_obj_table.clear();
    this.#in_obj_table.rows.add(tracking.objects);
    this.#in_obj_table.draw();

    // заполняем таблицу источников
    this.#ds_table.clear();
    this.#ds_table.rows.add(data_sources);
    this.#ds_table.draw();

    // заполняем таблицу соединений
    this.#cs_table.clear();
    this.#cs_table.rows.add(tracking.connections);
    this.#cs_table.draw();

    this.#update_arrive_chart(tracking);
  }

  #update_arrive_chart(value) {
    // добавляем график процесса прибытия оригинальных данных
    // т.е. тех которые прибыли с уникальным UID впервые в рамках данного исследования
    this.#transfer_chart.add("original", value.objects, (d) => {
      // свойства оригинальных объектов находятся либо в начала массива если он имеет размер 1
      // либо на второй позиции
      const i = d.versions.length === 1 ? d.versions[0] : d.versions[1];
      const t1 = i.t1;
      const t2 = i.t2;
      const s = i.s1;
      return [[t1, t2, s]];
    });

    if (1) {
      // добавляем график процесса прибытия дубликатов
      // т.е. тех которые прибыли с уникальным UID повторно, перезаписав начальные
      this.#transfer_chart.add("duplicates", value.objects, (d) => {
        // свойства дубликатов существуют только если количество версий > 1
        // и находятся в позициях 0, 2, 3, 4, ...
        let a = [];
        for (let j = 0; j < d.versions.length; j++) {
          if (j === 1) continue;
          const i = d.versions[j];
          const t1 = i.t1;
          const t2 = i.t2;
          const s = i.s1;
          a.push([t1, t2, s]);
        }
        return a;
      });
    }
    this.#transfer_chart.render();
  }

  get url() {
    return somi.url.study_tracking(this.#storage_name, this.#study_instance_uid);
  }

  // формирует идентификатор поля детализации
  #detail_id(id) {
    return this.#ctrl_id + "-details-" + id;
  }

  // формирует идентификатор элемента DOM для диаграммы
  #chart_id(id) {
    return this.#ctrl_id + "-chart-" + id;
  }

  // отображение доп. информации об объекте
  #render_object_details(obj_data) {
    const divCont = document.createElement("div");
    divCont.className = "container";
    for (let i = 0; i < obj_data.versions.length; i++) {
      const v = obj_data.versions[i];
      const a = [];
      const conn = this.#connection_by_cid.get(v.cid);
      a.push([somi.locale.gettext("CID"), v.cid]);
      if (conn !== undefined) {
        a.push([somi.locale.gettext("Source"), conn.caller]);
        a.push([somi.locale.gettext("Service"), conn.callee]);
      }
      if (i === 0) {
        a.push([somi.locale.gettext("Series Instance UID"), obj_data.series_uid]);
        const series = this.#series_by_uid.get(obj_data.series_uid);
        if (series !== undefined) {
          a.push([somi.locale.gettext("Modality"), series.modality]);
          a.push([somi.locale.gettext("Institution Name"), series.institution]);
          a.push([somi.locale.gettext("Station Name"), series.station]);
        }
      }
      {
        let uid_str = v.sop;
        const uid_props = uidprops.Mapping[v.sop];
        if (uid_props !== undefined) {
          const uid_name = uid_props["name"];
          if (uid_name !== undefined && uid_name.length) uid_str += " [" + uid_name + "]";
        }
        a.push([somi.locale.gettext("SOP Class UID"), uid_str]);
      }
      {
        let uid_str = v.xfr;
        const uid_props = uidprops.Mapping[v.xfr];
        if (uid_props !== undefined) {
          const uid_name = uid_props["name"];
          if (uid_name !== undefined && uid_name.length) uid_str += " [" + uid_name + "]";
        }
        a.push([somi.locale.gettext("Transfer Syntax UID"), uid_str]);
      }
      a.push([somi.locale.gettext("Receive begin time"), SomiViewUnit.timestamp_ms(v.t1, somi.locale)]);
      a.push([
        somi.locale.gettext("Receive finish time"),
        SomiViewUnit.timestamp_ms(v.t2) + ` (+${(BigInt(v.t2) - BigInt(v.t1)).toString()} ms)`,
      ]);
      a.push([
        somi.locale.gettext("Saving begin time"),
        SomiViewUnit.timestamp_ms(v.t3) + ` (+${(BigInt(v.t3) - BigInt(v.t2)).toString()} ms)`,
      ]);
      a.push([somi.locale.gettext("Size"), SomiViewUnit.datasize(v.s1, somi.locale)]);
      a.push([
        somi.locale.gettext("Transfer Rate"),
        SomiViewUnit.datarate(Number(1000n * (BigInt(v.s1) / (BigInt(v.t2) - BigInt(v.t1) + 1n))), somi.locale),
      ]);

      {
        const divRow = document.createElement("div");
        divRow.className = "row mb-1";
        if (i) divRow.classList.add("mt-2");
        const divCol = document.createElement("div");
        divCol.className = "col-sm fw-semibold";
        if (i === 0) {
          divCol.textContent =
            somi.locale.gettext("instance #") + (i + 1).toString() + " (" + somi.locale.gettext("original") + ")";
        } else {
          divCol.textContent =
            somi.locale.gettext("instance #") +
            (i + 1).toString() +
            " (" +
            somi.locale.gettext("duplicate") +
            ", +" +
            SomiViewUnit.period_ms(Math.abs(Number(BigInt(v.t1) - BigInt(obj_data.versions[i - 1].t1))), somi.locale) +
            ")";
        }
        divRow.appendChild(divCol);
        divCont.appendChild(divRow);
      }

      for (let j = 0; j < a.length; j++) {
        const divRow = document.createElement("div");
        divRow.className = "row mb-1";
        const divColName = document.createElement("div");
        divColName.className = "col-sm-2 bg-body-tertiary";
        divColName.textContent = a[j][0];
        divRow.appendChild(divColName);
        const divColValue = document.createElement("div");
        divColValue.className = "col-sm-10";
        divColValue.textContent = a[j][1];
        divRow.appendChild(divColValue);

        divCont.appendChild(divRow);
      }
    }
    return divCont;
  }
}

export { SomiStudyTrackingInfo };
