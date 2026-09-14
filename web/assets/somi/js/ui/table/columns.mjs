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
 * Класс работы со списком отображаемых колонок таблицы
 */

import { somi } from "#somi/somiweb.mjs";

class SomiUITableColumns {
  // идентификатор HTML таблицы
  #table_ctrl_id;

  // список свойств колонок данных
  #columns;

  constructor(table_ctrl_id, columns, options = {}) {
    this.#table_ctrl_id = table_ctrl_id;

    this.#columns = columns;
  }

  // инициализация структур HTML таблицы на основе которой создается DataTable
  init() {
    const table = document.getElementById(this.#table_ctrl_id);
    table.replaceChildren();

    const thead = table.createTHead();
    const tbody = table.createTBody();

    const hRow = thead.insertRow();
    for (const c of this.#columns) {
      const th = document.createElement("th");
      th.textContent = c.title;
      if (c.description != c.title) th.title = c.description;
      hRow.appendChild(th);
    }

    // даём возможность инициализироваться колонкам
    for (const c of this.#columns) {
      c.init();
    }
  }

  // метод формирования конфигурации полей DataTable.columns
  dt_columns() {
    const r = [];
    for (const c of this.#columns) {
      r.push(c.definition());
    }
    return r;
  }

  // метод формирования конфигурации полей DataTable.order
  dt_order() {
    let order = [];
    for (let i = 0; i < this.#columns.length; i++) {
      const c = this.#columns[i];
      const def_order = c.def_order;
      if (def_order !== undefined) {
        order.push([i, def_order]);
      }
    }
    return order;
  }

  // задание дополнительных параметров запроса данных
  // в dt_params то что приходит от DataTable https://datatables.net/manual/server-side
  reqparams(dt_params) {
    let r = {};
    for (let i = 0; i < this.#columns.length; i++) {
      const c = this.#columns[i];
      let params = c.reqparams(i, dt_params);
      for (const name in params) {
        if (name in r) {
          if (!Array.isArray(r[name])) {
            r[name] = [r[name]];
          }
          if (Array.isArray(params[name])) {
            for (const pv of params[name]) {
              r[name].push(pv);
            }
          } else r[name].push(params[name]);
        } else r[name] = params[name];
      }
    }
    return r;
  }

  // вызывается в конце инициализации таблицы
  // даёт возможность каждой колонке поменять свой вид,
  // зарегистрировать обработчики и т д
  initComplete(dt) {
    let has_searchable = false;
    for (let idx = 0; idx < this.#columns.length; idx++) {
      const c = this.#columns[idx];
      c.initComplete(dt, dt.column(idx));
      if (!has_searchable) has_searchable = c.searchable;
    }

    if (has_searchable) {
      const items = dt.table().node().querySelectorAll(".column_search");
      items.forEach((item) => {
        // предотвращаем изменение сортировки таблицы при нажатии на элементы поиска
        item.addEventListener("click", function (event) {
          event.stopPropagation();
        });
        item.addEventListener("keydown", (event) => {
          if (event.key === "Enter") {
            event.preventDefault();
            this.search(dt.table());
            dt.table().draw();
          }
        });
      });
    }
  }

  // метод определения и установки параметров поиска для каждой колонки
  // это необходимо делать чтобы в момент ajax.reload() до reqparams дошли данные
  // введённые пользователем
  search(table) {
    for (let idx = 0; idx < this.#columns.length; idx++) {
      const c = this.#columns[idx];
      c.search(table, table.column(idx));
    }
  }

  // метод очистки параметров поиска всех колонок
  reset_search(table) {
    for (let idx = 0; idx < this.#columns.length; idx++) {
      const c = this.#columns[idx];
      c.reset_search(table, table.column(idx));
    }
  }
}

export { SomiUITableColumns };
