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

// работа с структурой поля DICOM Web

class SomiDicomField {
  // ссылка на структуру данных поля
  #data;

  #name;
  // опциональное имя DICOM поля

  constructor(field_data, field_name) {
    this.#data = field_data;
    this.#name = field_name;
  }

  get name() {
    return this.#name;
  }

  get vr() {
    return this.#data.vr;
  }

  get length() {
    if (!("Value" in this.#data) || !Array.isArray(this.#data["Value"])) return 0;
    return this.#data["Value"].length;
  }

  value(pos, def_value = "") {
    if (!("Value" in this.#data) || !Array.isArray(this.#data["Value"]) || pos < 0 || pos >= this.#data["Value"].length)
      return def_value;

    let v = this.#data.Value[pos];

    switch (this.vr) {
      case "PN": {
        // то специфично для СОМИ, для стандарта следует расширить
        if (typeof v !== "object" || !("Alphabetic" in v)) return def_value;
        v = v["Alphabetic"];
      }
    }
    return v;
  }

  values(def_value = []) {
    if (!("Value" in this.#data) || !Array.isArray(this.#data["Value"])) return def_value;
    let r = [];
    for (const v of this.#data.Value) {
      switch (this.#data.vr) {
        case "PN":
          {
            // то специфично для СОМИ, для стандарта следует расширить
            if (typeof v !== "object" || !("Alphabetic" in v)) {
              r.push(null);
            } else {
              r.push(v["Alphabetic"]);
            }
          }
          break;
        default:
          r.push(v);
          break;
      }
    }
    return r;
  }
}

export { SomiDicomField };
