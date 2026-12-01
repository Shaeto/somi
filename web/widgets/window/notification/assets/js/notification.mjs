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

// интерфейс уведомлений пользователя через модальное окно

class SomiNotificationInterface {
  #modal_id;
  #modal;

  constructor(modal_id) {
    this.#modal_id = modal_id;
  }

  init() {
    if (this.#modal === undefined) {
      let elem = document.getElementById(this.#modal_id);

      // временный код
      // исправляется странное уведомление браузера
      // Blocked aria-hidden on an element because its descendant retained focus...
      elem.addEventListener("hide.bs.modal", (event) => {
        if (document.activeElement instanceof HTMLElement) {
          document.activeElement.blur();
        }
      });

      this.#modal = new bootstrap.Modal(elem, {});
    }
  }

  // отображение окна уведомления
  // возвращает обещание на реакцию пользователя
  show(options) {
    this.init();

    let elem = document.getElementById(this.#modal_id);

    let btn_prim = elem.querySelector(".modal-footer .btn-primary");
    let btn_sec = elem.querySelector(".modal-footer .btn-secondary");

    if (typeof options !== "undefined") {
      if (options.btn1_text !== undefined) {
        if (typeof btn_prim !== "undefined") {
          btn_prim.innerHTML = "";
          btn_prim.appendChild(document.createTextNode(options.btn1_text));
        }
      }

      if (options.btn2_text !== undefined) {
        btn_sec.classList.remove("d-none");
        if (typeof btn_sec !== "undefined") {
          btn_sec.innerHTML = "";
          btn_sec.appendChild(document.createTextNode(options.btn2_text));
        }
      } else {
        btn_sec.classList.add("d-none");
      }

      let titleIcon = document.getElementById("modalNotificationWindowIcon");
      if (typeof titleIcon !== "undefined") {
        if (options.titleIcon !== undefined) {
          titleIcon.setAttribute("href", "#" + options.titleIcon);
        } else {
          titleIcon.setAttribute("href", "");
        }
      }

      let titleText = document.getElementById("modalNotificationWindowTitle");
      if (typeof titleText !== "undefined") {
        titleText.innerHTML = "";

        if (options.title !== undefined) {
          titleText.appendChild(document.createTextNode(options.title));
        }
      }

      let body = elem.querySelector(".modal-body");
      if (typeof body !== "undefined") {
        body.innerHTML = "";

        if (Object.hasOwn(options, "body")) {
          // за тела уведомления построение отвечает вызывающий
          if (typeof options.body === "function") {
            body.appendChild(options.body());
          } else if (options.body !== undefined) {
            body.appendChild(document.createElement("p").appendChild(document.createTextNode(options.body)));
          }
        } else if (Object.hasOwn(options, "table")) {
          // строим таблицу на основе информации о колонках и ссылке на данные
          const columns = options.table.columns;
          const entries = options.table.data;
          let header_msg;
          if (Object.hasOwn(options.table, "description")) {
            header_msg = options.table.description;
          } else {
            header_msg = somi.locale
              .ngettext(
                "You have selected to delete one record",
                "You have selected to delete %d records",
                entries.length,
              )
              .replace("%d", entries.length);
          }

          let d1 = document.createElement("div");
          if (header_msg) {
            d1.appendChild(document.createElement("p").appendChild(document.createTextNode(header_msg)));
          }
          let tbl = document.createElement("table");
          tbl.setAttribute("class", "table");

          // формируем заголовок
          let tblHead = document.createElement("thead");
          let row = document.createElement("tr");
          for (let i = 0; i <= columns.length; i++) {
            let th = document.createElement("th");
            th.setAttribute("scope", "col");
            if (i == 0) {
              th.appendChild(document.createTextNode("#"));
            } else {
              th.appendChild(document.createTextNode(columns[i - 1].title));
            }
            row.appendChild(th);
          }
          tblHead.appendChild(row);
          tbl.appendChild(tblHead);

          // формируем тело таблицы
          let tblBody = document.createElement("tbody");
          for (let i = 0; i < entries.length; i++) {
            row = document.createElement("tr");
            for (let j = 0; j <= columns.length; j++) {
              if (j == 0) {
                let th = document.createElement("th");
                th.setAttribute("scope", "row");
                th.appendChild(document.createTextNode(`${i + 1}`));
                row.appendChild(th);
              } else {
                let td = document.createElement("td");
                td.innerHTML = columns[j - 1].render(entries[i]);
                row.appendChild(td);
              }
            }
            tblBody.appendChild(row);
          }
          tbl.appendChild(tblBody);

          d1.appendChild(tbl);
          body.appendChild(d1);
        }
      }
    }

    this.#modal.show();

    return new Promise((resolve) => {
      let primaryButton = false;

      if (typeof btn_prim !== "undefined") {
        btn_prim.addEventListener("click", (event) => {
          primaryButton = true;
        });
      }

      elem.addEventListener("hidden.bs.modal", (event) => {
        resolve(primaryButton);
      });
    });
  }
}

export { SomiNotificationInterface };
