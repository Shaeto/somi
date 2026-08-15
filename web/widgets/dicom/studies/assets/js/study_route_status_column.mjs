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
