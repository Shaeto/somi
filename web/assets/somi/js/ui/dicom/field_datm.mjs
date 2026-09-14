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
 * Класс отображения содержимого двух DA + TM связанных DICOM WEB в DOM
 */

import { SomiUIDicomField } from "./field.mjs";
import { SomiDicomField } from "../../dicom/field.mjs";

class SomiUIDicomDatePlusTimeField {
  // сылка на класс DA поля
  #field_da;

  // сылка на класс TM поля
  #field_tm;

  constructor(field_da, field_tm) {
    this.#field_da = field_da;
    this.#field_tm = field_tm;
  }

  render(pos = -1, locale) {
    let r_da, r_tm;

    if (this.#field_da !== undefined) {
      r_da = new SomiUIDicomField(this.#field_da).render(0, locale);
    }

    if (this.#field_tm !== undefined) {
      r_tm = new SomiUIDicomField(this.#field_tm).render(0, locale);
    }

    let s = "";

    if (r_da !== undefined) s += r_da;
    if (r_tm !== undefined) {
      if (s.length) s += " ";
      s += r_tm;
    }

    return s;
  }
}

export { SomiUIDicomDatePlusTimeField };
