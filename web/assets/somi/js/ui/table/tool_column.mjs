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
 * Класс отображения и управления инструментальной колонкой с отображением результата в подвале строки таблицы
 */

import { SomiUITableColumn } from "./column.mjs";

class SomiUIToolTableColumn extends SomiUITableColumn {
  // описание инструментов [ { name: <string>, title: <string>, icons: [<string>, ...], render: <string/function> } ]
  #tools = [];

  // список ссылок на подвалы строк таблицы
  #footers = new Map();

  constructor(title, tools, options = {}) {
    super(undefined, title, options);
    this.#tools = tools;
  }

  init() {
    super.init();
  }

  get searchable() {
    return false;
  }

  get orderable() {
    return false;
  }

  definition() {
    let def = super.definition();
    def["width"] = "1%";
    def["className"] = "somi-column-details-control";
    return def;
  }

  render(data, type, row, meta, locale) {
    let s = '<div class="d-flex flex-nowrap">';
    for (let i = 0; i < this.#tools.length; i++) {
      const tool = this.#tools[i];
      let r =
        '<div class="w-auto ' +
        (i !== 0 ? "ms-2 " : "") +
        tool.name +
        '" role="button">' +
        this.#icon(tool, 0) +
        "</div>";
      s += r;
    }
    s += "</div>";
    return s;
  }

  initComplete(table) {
    super.initComplete(table);

    for (const tool of this.#tools) {
      table.on("click", "div." + tool.name, (e) => {
        const tr = e.target.closest("tr");
        const row = table.row(tr);
        this.#trigger_footer(e.target, row, tool);
      });
    }

    table.on("user-select", function (e, dt, type, cell, originalEvent) {
      if ($(cell.node()).hasClass("somi-column-details-control")) {
        e.preventDefault();
      }
    });

    // сборка мусора, автоматически удаляем ссылку на подвал строки
    table.on("draw", () => {
      for (const id of this.#footers.keys()) {
        const row = table.row("#" + id);
        if (row !== undefined && !row.child.isShown()) {
          this.#footers.delete(id);
        }
      }
    });
  }

  // функция отображения и скрытия подвала записи
  #trigger_footer(target, row, footer) {
    const row_id = row.id();
    const prev_footer = this.#footers.get(row_id);
    if (prev_footer !== undefined) {
      // так, подвал уже кем то занят: - товарищ Фарфуркис, устраните.
      const iconDiv = row.node().querySelector("div." + prev_footer.name);
      if (iconDiv) {
        // меняем иконку связанную с открытым элементом на первую
        if (prev_footer.icons.length > 1) {
          iconDiv.innerHTML = this.#icon(prev_footer, 0);
        }
        iconDiv.style.borderBottomStyle = "none";
      }
      if (prev_footer.name === footer.name) {
        // такой же элемент как указан в вызове - уже открыт, закрываем подвал
        row.child.remove();
        this.#footers.delete(row_id);
        return;
      }
    }

    this.#footers.set(row_id, footer);

    const r = footer.render(target, row);
    if (r !== undefined) {
      const iconDiv = row.node().querySelector("div." + footer.name);

      if (typeof r === "object" && typeof r.then === "function") {
        // смахивает на обещание ...
        r.then(
          (row_details) => {
            if (row_details !== undefined)
              row
                .child(
                  this.#render_footer(row_details, footer, row),
                  "child border border-4 border-secondary border-bottom-0 border-top-0 border-end-0",
                )
                .show();
            // меняем иконку вызывающей кнопки на вторую, если это возможно
            if (iconDiv) {
              iconDiv.innerHTML = this.#icon(footer, footer.icons.length ? 1 : 0);
              iconDiv.style.borderBottomStyle = "dotted";
            }
          },
          (error) => {
            console.log(error);
            row.child.remove();
          },
        );
      } else {
        if (r !== undefined) {
          row
            .child(
              this.#render_footer(r, footer, row),
              "child border border-4 border-secondary border-bottom-0 border-top-0 border-end-0",
            )
            .show();
        }
        // меняем иконку вызывающей кнопки на вторую, если это возможно
        if (iconDiv) {
          iconDiv.innerHTML = this.#icon(footer, footer.icons.length ? 1 : 0);
          iconDiv.style.borderBottomStyle = "dotted";
        }
      }
    } else row.child.remove();
  }

  // отображения иконки инструмента
  #icon(tool, num) {
    if (num === undefined || num >= tool.icons.length) num = 0;
    const title = Array.isArray(tool.title) ? tool.title[num] : tool.title;
    const svg =
      '<svg class="bi"><title>' +
      title +
      '</title><use href="' +
      tool.icons[num] +
      '" width="100%" height="100%"></use></svg>';

    return svg;
  }

  // отображение инструментов в заголовке подвала строки
  #header(tool, row) {
    let r = null;
    if (tool.header !== undefined) {
      if (typeof tool.header === "function") {
        r = tool.header(row);
      } else
        r = tool.header;
    }
    return r;
  }

  // формирование элементов подвала
  // r - содержимое сформированное кодом инструмента (render)
  // tool - ссылка на свойства инструмента
  // data - данные строки
  #render_footer(r, tool, row) {
    const divCont = document.createElement("div");
    divCont.className = "container";

    const child_toolbar = this.#header(tool, row);
    if (child_toolbar) {
      const divRow = document.createElement("div");
      divRow.className = "row";
      const divCol = document.createElement("div");
      divCol.className = "col";
      if (child_toolbar instanceof Node)
      divCol.appendChild(child_toolbar);
      else
      divCol.innerHTML = child_toolbar;
      divRow.appendChild(divCol);
      divCont.appendChild(divRow);
    }

    const divRow = document.createElement("div");
    divRow.className = "row";
    const divCol = document.createElement("div");
    divCol.className = "col";
    if (r instanceof Node) divCol.appendChild(r);
    else divCol.innerHTML = r;
    divRow.appendChild(divCol);
    divCont.appendChild(divRow);
    return divCont;
  }
}

export { SomiUIToolTableColumn };
