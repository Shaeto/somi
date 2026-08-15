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
