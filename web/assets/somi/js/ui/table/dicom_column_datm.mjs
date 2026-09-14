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
