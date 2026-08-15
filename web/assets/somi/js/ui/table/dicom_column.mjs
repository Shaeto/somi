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
 * Класс отображения содержимого DICOM WEB поля в колонке таблицы
 */

import { SomiUITableColumn } from "./column.mjs";
import { SomiUIDicomField } from "../dicom/field.mjs";
import { SomiDicomField } from "../../dicom/field.mjs";

class SomiUIDicomFieldTableColumn extends SomiUITableColumn {
  constructor(tag, title, options = {}) {
    super(tag, title, options);
  }

  render(data, type, row, meta, locale) {
    const v = this.value(row);
    if (v === null) return "";
    const field = new SomiUIDicomField(new SomiDicomField(v));
    return field.render(SomiUIDicomField.ALL_VALUES, locale);
  }

  reqparams(col_idx, dt_params) {
    let p = super.reqparams(col_idx, dt_params);
    p["includefield"] = this.name;
    if (Array.isArray(dt_params.order)) {
      for (let i = 0; i < dt_params.order.length; i++) {
        if (dt_params.order[i].column == col_idx) {
          p["sorting"] = this.name + ":" + dt_params.order[i].dir;
          break;
        }
      }
    }
    return p;
  }
}

export { SomiUIDicomFieldTableColumn };
