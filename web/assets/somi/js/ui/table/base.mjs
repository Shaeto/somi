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
 * Базовый класс отображения табличных данных СОМИ
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiUITableColumns } from "#somi/ui/table/columns.mjs";
import { SomiUIRecordNumberTableColumn } from "#somi/ui/table/recnum_column.mjs";

class SomiUITable extends SomiUIControl {
  // идентификатор DOM элемента для отображения таблицы
  #table_id;

  // ссылка на объект DataTable
  #table;

  // класс списка колонок
  #columns;

  constructor(table_id, options = {}) {
    super(options);

    this.#table_id = table_id;
  }

  // метод инициализации таблицы и принадлежащих ей ресурсов
  init() {
    // тут гарантировано наличие ресурсов интернационализации

    super.init();

    // создаём колонки
    const columns = this.init_columns();
    // инициализация класса колонок, который создаст необходимые HTML элементы таблицы
    columns.init();
    this.#columns = columns;

    const table_config = {
      language: somi.locale.datatable,
      autoWidth: true,
      select: {
        style: "os",
        selector: "tr:not(.child) td",
      },
      searching: this.option("searching") ?? true,
      processing: this.option("processing") ?? true,
      serverSide: this.option("serverSide") ?? false,
      typeDetect: this.option("typeDetect") ?? false,
      layout: {
        topStart: {
          buttons: [
            {
              className: "ms-1 btn-sm",
              name: "reset_search",
              text: somi.locale.gettext("Clear"),
              titleAttr: somi.locale.gettext("Clear current search parameters"),
              enabled: false,
              action: (e, dt, node, config) => {
                this.#columns.reset_search(this.#table);
                this.search();
              },
            },
            {
              className: "btn-sm",
              name: "search",
              text: somi.locale.gettext("Search"),
              titleAttr: somi.locale.gettext("Find using current parameters"),
              enabled: true,
              action: (e, dt, node, config) => {
                this.search();
              },
            },
          ],
        },
        topEnd: {
          buttons: [
            {
              className: "btn-sm",
              name: "remove",
              text: somi.locale.gettext("Remove"),
              enabled: false,
              action: (e, dt, node, config) => {
                let rows = this.#table.rows({
                  selected: true,
                });
                if (rows.count() > 0) {
                  // заказываем удаление с подтверждением от пользователя
                  // ждем отчета о количестве удаленных записей
                  this.remove(rows.data()).then((removed) => {
                    if (removed > 0) {
                      this.search();
                    }
                  });
                }
              },
            },
          ],
        },
      },
      columns: this.#dt_columns(),
      order: this.#dt_order(),
      initComplete: function (settings, json) {
        // даём возможность классу колонок поработать с визуальным состоянием
        // и зарегистрировать необходимые обработчики
        columns.initComplete(this.api());
        // this.#table.api().columns.adjust();
      },
    };

    if (this.option("serverSide")) {
      table_config["ajax"] = this.ajax();
    } else {
      table_config["data"] = this.data();
    }

    if ("rowId" in this && typeof this.rowId === "function") {
      table_config["rowId"] = this.rowId.bind(this);
    }

    this.#table = $(document.getElementById(this.#table_id)).DataTable(table_config);

    // управляем состоянием кнопок в зависимости от количества выбранных записей
    this.#table.on("select deselect", () => {
      var selectedRows = this.#table
        .rows({
          selected: true,
        })
        .count();

      this.#table.button("view:name").enable(selectedRows === 1);
      this.#table.button("remove:name").enable(selectedRows > 0);
    });

    // реакция на окончание поиска
    this.#table.on("search.dt", () => {
      this.#table.button("reset_search:name").enable(this.#num_search_values() != 0);
    });

    // отображение процесса поиска
    this.#table.on("processing.dt", (e, settings, processing) => {
      if (processing) {
        this.#table.buttons("search:name").disable();
        this.#table.buttons("search:name").processing(true);
      } else {
        this.#table.buttons("search:name").processing(false);
        this.#table.buttons("search:name").enable();
      }
    });
  }

  get table() {
    return this.#table;
  }

  get table_id() {
    return this.#table_id;
  }

  get columns() {
    return this.#columns;
  }

  // инициализация списка колонок
  init_columns() {
    return new SomiUITableColumns(this.table_id, [new SomiUIRecordNumberTableColumn("#")]);
  }

  // возвращает количество непустых параметров поиска
  #num_search_values() {
    let num_active_search_cols = 0;
    this.#table.columns().every(function () {
      let column = this;
      if (column.search().length) num_active_search_cols++;
    });
    return num_active_search_cols;
  }

  // формирование списка колонок для инициализации таблицы
  #dt_columns() {
    let cols = this.#columns.dt_columns();
    return cols;
  }

  // формирование списка упорядочивания колонок для инициализации таблицы
  #dt_order() {
    let order = this.#columns.dt_order();
    return order;
  }

  remove(entries) {
    return Promise.resolve();
  }

  // инициирует новый запрос данных согласно параметрам поиска
  search() {
    this.#columns.search(this.#table);
    if (this.option("serverSide")) {
      this.#table.ajax.url(this.url).load();
    } else {
      this.#table.draw();
    }
  }

  // получение ссылки на массив данных для отображения
  // вызывается если serverSide: false
  data() {
    return [];
  }

  // получение параметров AJAX запроса массива данных для отображения
  // вызывается если serverSide: true
  ajax() {}

  get url() {
  }
}

export { SomiUITable };
