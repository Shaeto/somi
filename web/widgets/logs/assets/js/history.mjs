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
 * Класс отображения истории журналов СОМИ
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { SomiViewType, SomiViewUnit } from "#somi/view.mjs";
import { SomiLogStream } from "#somi/log/stream.mjs";

class SomiLogHistoryTable extends SomiUIControl {
  // идентификатор DOM элемента для отображения таблицы
  #ctrl_id;

  // объект DataTable
  #table;

  #stream;

  // первоначальные параметры поиска
  #init_search_params;

  constructor(ctrl_id, options = {}) {
    super(options);

    if (options.search !== undefined && Object.keys(options.search).length) {
      this.#init_search_params = options.search;
    }

    this.#ctrl_id = ctrl_id;
  }

  init() {
    super.init();

    this.#table = $(document.getElementById(this.#ctrl_id)).DataTable({
      searching: false,
      ordering: false,
      paging: false,
      language: somi.locale.datatable,
      columns: [
        {
          data: "t",
          className: "text-nowrap",
          render: function (data, type, row) {
            if (type === "display") {
              return SomiViewUnit.timestamp_ms(+data);
            }
            return data;
          },
        },
        {
          data: "lvl",
          render: function (data, type, row) {
            if (type === "display") {
              switch (data) {
                case 1:
                  return '<span class="text-bg-audit px-2">A</span>';
                case 3:
                  return '<span class="text-bg-danger px-2">E</span>';
                case 4:
                  return '<span class="text-bg-warning px-2">W</span>';
                case 5:
                  return '<span class="text-bg-info px-2">N</span>';
                case 6:
                  return '<span class="text-bg-info px-2">I</span>';
                case 7:
                  return '<span class="text-bg-debug px-2">D</span>';
              }
            }
            return data === undefined ? "" : data;
          },
        },
        {
          data: "m",
          render: function (data, type, row) {
            // If display data is requested convert new line to <br>
            if (type === "display") {
              return data.replace(/\r\n|\r|\n/g, "<br />");
            }
            // Otherwise return unaltered data
            return data;
          },
        },
      ],
      layout: {
        topStart: {
          buttons: [
            {
              name: "prev_log",
              text: "<<",
              className: "btn btn-secondary btn-sm",
              action: (e, dt, node, config) => {
                this.prev_page();
              },
            },
            {
              name: "next_log",
              text: ">>",
              className: "btn btn-secondary btn-sm",
              action: (e, dt, node, config) => {
                this.next_page();
              },
            },
          ],
        },
        topEnd: {
          div: {
            id: this.#ctrl_id + "-somi-search-status",
          },
        },
        bottomStart: {},
      },
    });

    if (this.#init_search_params !== undefined) this.search(this.#init_search_params);
  }

  search(params) {
    this.#stream = new SomiLogStream(somi.url, params);
    this.next_page(true);
  }

  status_line(text) {
    let s = '<small class="text-secondary">';

    if (this.#stream !== undefined) {
      if (this.#stream.modules.length == 0) {
        s += somi.locale.gettext("<b>all</b> logs");
      } else {
        s +=
          "<b>" +
          this.#stream.modules.length +
          "</b> " +
          (this.#stream.modules.length > 1 ? somi.locale.gettext("logs") : somi.locale.gettext("log"));
      }
      s += ", " + somi.locale.gettext("severity") + " &gt;= <b>" + this.#stream.severity + "</b>";
      if (this.#stream.text.length) s += ", <b>" + somi.locale.gettext("filtered") + "</b>";
    }
    s += "</small>";

    let statusDiv = document.getElementById(this.#ctrl_id + "-somi-search-status");
    if (statusDiv) {
      statusDiv.innerHTML = s;
    }
  }

  // can_show_empty определяет можно ли показать пустую таблицу если пришли пустые данные
  next_page(can_show_empty) {
    const num = 10;

    this.#table.buttons("prev_log:name").disable();
    this.#table.buttons("next_log:name").disable();

    let spinit = false;
    if (this.#stream.avail_next() < num) {
      this.#table.buttons("next_log:name").processing(true);
      spinit = true;
    }

    this.#stream.next(num).then(
      (data) => {
        if (spinit) this.#table.buttons("next_log:name").processing(false);

        if (data.length) {
          this.#table.clear().rows.add(data).draw();
        } else {
          if (can_show_empty) {
            this.#table.clear().draw();
          }
        }

        this.#table.buttons("prev_log:name").enable();
        this.#table.buttons("next_log:name").enable();

        this.status_line();
      },
      (error) => {
        if (spinit) this.#table.buttons("next_log:name").processing(false);

        this.#table.buttons("prev_log:name").enable();
        this.#table.buttons("next_log:name").enable();

        if (error.response !== undefined && "message" in error.response)
          somi.notification.show({
            titleIcon: "exclamation-triangle",
            title: somi.locale.gettext("Search log error!"),
            btn1_text: somi.locale.gettext("OK"),
            body: error.response.message,
          });
      },
    );
  }

  prev_page() {
    const num = 10;

    this.#table.buttons("prev_log:name").disable();
    this.#table.buttons("next_log:name").disable();

    let spinit = false;
    if (this.#stream.avail_prev() < num) {
      this.#table.buttons("prev_log:name").processing(true);
      spinit = true;
    }

    this.#stream.prev(num).then(
      (data) => {
        if (spinit) this.#table.buttons("prev_log:name").processing(false);

        if (data.length) this.#table.clear().rows.add(data).draw();

        this.#table.buttons("prev_log:name").enable();
        this.#table.buttons("next_log:name").enable();

        this.status_line();
      },
      (error) => {
        if (spinit) this.#table.buttons("prev_log:name").processing(false);
        this.#table.buttons("prev_log:name").enable();
        this.#table.buttons("next_log:name").enable();

        if (error.response !== undefined && "message" in error.response)
          somi.notification.show({
            titleIcon: "exclamation-triangle",
            title: somi.locale.gettext("Search log error!"),
            btn1_text: somi.locale.gettext("OK"),
            body: error.response.message,
          });
      },
    );
  }
}

export { SomiLogHistoryTable };
