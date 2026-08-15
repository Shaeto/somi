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
 * Класс отображения содержимого двух DA + TM связанных DICOM WEB полей в колонке таблицы
 */

import { SomiUITableColumn } from "./column.mjs";
import { SomiDicomField } from "../../dicom/field.mjs";
import { SomiUIDicomDatePlusTimeField } from "../dicom/field_datm.mjs";

class SomiUIDicomDatePlusTimeFieldTableColumn extends SomiUITableColumn {
  // тэг DA поля
  #tag_da;

  // тэг TM поля
  #tag_tm;

  constructor(tag_da, tag_tm, title, options = {}) {
    super(tag_da + "_" + tag_tm, title, options);
    this.#tag_da = tag_da;
    this.#tag_tm = tag_tm;
  }

  render(data, type, row, meta, locale) {
    let field_da, field_tm;

    if (this.#tag_da !== undefined) {
      field_da = new SomiDicomField(row[this.#tag_da]);
    }

    if (this.#tag_tm !== undefined) {
      field_tm = new SomiDicomField(row[this.#tag_tm]);
    }

    return new SomiUIDicomDatePlusTimeField(field_da, field_tm).render(0, locale);
  }

  reqparams(col_idx, dt_params) {
    let p = super.reqparams(col_idx, dt_params);
    p["includefield"] = [this.#tag_da, this.#tag_tm];
    for (let i = 0; i < dt_params.order.length; i++) {
      if (dt_params.order[i].column == col_idx) {
        p["sorting"] = this.#tag_da + ":" + dt_params.order[i].dir + ";" + this.#tag_tm + ":" + dt_params.order[i].dir;
        break;
      }
    }
    return p;
  }
}

export { SomiUIDicomDatePlusTimeFieldTableColumn };
