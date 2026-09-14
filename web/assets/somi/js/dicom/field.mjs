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
