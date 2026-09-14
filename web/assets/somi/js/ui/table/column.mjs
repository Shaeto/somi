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
 * Класс общих свойств колонки таблицы
 */

import { somi } from "../../somiweb.mjs";
import { SomiUIUtils } from "../util.mjs";
import { SomiViewType, SomiViewUnit } from "../../view.mjs";

class SomiUITableColumn {
  // имя колонки
  #name;

  // заголовок колонки
  #title;

  // опциональные свойства колонки
  #options;

  // опциональный элемент отвечающий за ввод данных для поиска
  #searchElement;

  constructor(name, title, options = {}) {
    this.#name = name;
    this.#title = title;
    this.#options = options;
  }

  get name() {
    return this.#name;
  }

  get title() {
    return this.#title;
  }

  get description() {
    if ("description" in this.#options) return this.#options.description;
    return this.title;
  }

  get searchable() {
    if ("searchable" in this.#options) return this.#options.searchable;
    return false;
  }

  get orderable() {
    if ("orderable" in this.#options) return this.#options.orderable;
    return false;
  }

  get def_order() {
    if (this.orderable) return this.#options["def_order"];
    return undefined;
  }

  init() {
    this.initSearchElement();
  }

  definition() {
    let def = {};

    def["searchable"] = this.searchable;
    def["orderable"] = this.orderable;
    def["type"] = "string";

    const name = this.name;
    if (name !== undefined) {
      def["name"] = name;
      def["data"] = name;
    } else def["data"] = null;

    if (typeof this.render === "function") {
      def["render"] = (data, type, row, meta) => {
        return this.render(data, type, row, meta, somi.locale);
      };
    }
    return def;
  }

  reqparams(col_idx, dt_params) {
    let params = {};

    if (this.searchable) {
      const search_value = dt_params.columns[col_idx].search.value;
      if (search_value.length) {
        const name = this.name;
        if (name) {
          params[name] = search_value;
        }
      }
    }
    return params;
  }

  initComplete(table, column) {
    if (this.searchable && this.searchElement) {
      // замещаем элемент заголовка колонки
      column.title(this.searchElement);
    }
  }

  initSearchElement() {
    if (this.searchable) {
      // формируем визуальные элементы ввода данных для поиска
      const search = this.#options.search;
      if (search && search.select) {
        const inputElement = document.createElement("select");
        if (this.name)
          inputElement.name = this.name;
        inputElement.className = "column_search w-100";
        if (this.title) {
          const option = document.createElement("option");
          option.value = "";
          option.textContent = this.title;
          option.disabled = true;
          option.selected = true;
          option.hidden = true;
          option.title = this.description;
          inputElement.add(option);
        }

        search.select.options.forEach((data) => {
          const option = document.createElement("option");
          option.value = data.value;
          option.textContent = data.text;
          inputElement.add(option);
        });

        this.searchElement = inputElement;
      } else {
        const inputElement = document.createElement("input");
        if (this.name)
          inputElement.name = this.name;
        inputElement.type = "search";
        inputElement.placeholder = this.title;
        inputElement.title = this.description;
        inputElement.className = "column_search w-100";

        this.searchElement = inputElement;
      }
    }
  }

  // метод вызывается для заполнения ввода пользователя в структуры поиска DT
  search(table, column) {
    if (this.searchable) {
      let inputValue;

      if (this.searchElement) {
        inputValue = this.searchElement.value;
      }

      if ("search" in this.#options && "filter" in this.#options.search) {
        const filter = this.#options.search.filter;
        if (typeof filter === "function") {
          column.search(filter.bind(this, inputValue));
        } else column.search(filter);
      } else column.search(inputValue ? inputValue : "");
    }
  }

  // метод вызывается для очистки параметров поиска данной колонки
  reset_search(table, column) {
    if (this.searchable && this.searchElement) {
      this.searchElement.value = "";
      column.search("");
    }
  }

  get searchElement() {
    return this.#searchElement;
  }

  set searchElement(element) {
    this.#searchElement = element;
  }

  // получение исходных данных
  value(row) {
    const vt = typeof this.#options.value;
    if (vt === "function") {
      return this.#options.value(row);
    }
    if (this.name === undefined || !(this.name in row)) return null;
    const val = row[this.name];
    if (val === undefined) return null;
    return val;
  }
}

// отображение в колонке прямого отражения данных в текст
class SomiUIStringTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (v === null) return "";
    return v;
  }
}

// отображение в колонке прямого отражения данных в число
class SomiUINumberTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (type === "sort") {
      if (v === null) return 0;
      return Number(v);
    }
    if (v === null) return "";
    return Number(v);
  }
}

// отображение даты представленной в секундах от эпохи
class SomiUITimestampTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (type === "sort") {
      if (v === null) return 0;
      return Number(v);
    }
    if (v === null) return "";
    return SomiViewUnit.timestamp(v);
  }
}

// отображение даты представленной в милисекундах от эпохи
class SomiUITimestampMsTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (type === "sort") {
      if (v === null) return 0;
      return Number(v);
    }
    if (v === null) return "";
    return SomiViewUnit.timestamp_ms(v);
  }
}

// скорость передачи данных
class SomiUIDataRateTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (type === "sort") {
      if (v === null) return 0;
      return Number(v);
    }
    if (v === null) return "";
    return SomiViewUnit.datarate(v);
  }
}

// размер данных
class SomiUIDataSizeTableColumn extends SomiUITableColumn {
  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (type === "sort") {
      if (v === null) return 0;
      return Number(v);
    }
    if (v === null) return "";
    return SomiViewUnit.datasize(v);
  }
}

export {
  SomiUITableColumn,
  SomiUIStringTableColumn,
  SomiUITimestampTableColumn,
  SomiUITimestampMsTableColumn,
  SomiUIDataRateTableColumn,
  SomiUIDataSizeTableColumn,
  SomiUINumberTableColumn,
};
