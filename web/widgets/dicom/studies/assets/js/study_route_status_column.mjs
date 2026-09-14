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
 * Класс отображения DICOM WEB поля (7D73,"NS SOMI",1033) в колонке таблицы
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUIDicomFieldTableColumn } from "#somi/ui/table/dicom_column.mjs";
import { SomiUIStudyRouteStatusField } from "#somi/ui/dicom/field_route_status.mjs";
import { SomiDicomField } from "#somi/dicom/field.mjs";

class SomiUIStudyRouteStatusTableColumn extends SomiUIDicomFieldTableColumn {
  constructor(tag, title, options = {}) {
    super(tag, title, options);
  }

  render(data, type, row, meta, locale) {
    if (this.name === undefined || !(this.name in row)) return "";

    const field_data = row[this.name];
    if (field_data === undefined) return "";

    return new SomiUIStudyRouteStatusField(new SomiDicomField(field_data)).render(
      SomiUIStudyRouteStatusField.ALL_VALUES,
      locale,
    );
  }

  initSearchElement() {
    if (this.searchable) {
      const inputElement = document.createElement("select");
      if (this.name) inputElement.name = this.name;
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

      const optionsData = [
        { value: "", text: somi.locale.gettext("all statuses") },
        { value: 0, text: somi.locale.gettext("no") },
        { value: 1, text: somi.locale.gettext("in progress") },
        { value: 2, text: somi.locale.gettext("fully") },
        { value: 3, text: somi.locale.gettext("partially") },
        { value: 4, text: somi.locale.gettext("failed") },
      ];

      optionsData.forEach((data) => {
        const option = document.createElement("option");
        option.value = data.value;
        option.textContent = data.text;
        inputElement.add(option);
      });

      this.searchElement = inputElement;
    }
  }
}

export { SomiUIStudyRouteStatusTableColumn };
