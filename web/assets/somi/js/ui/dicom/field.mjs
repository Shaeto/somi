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

import { SomiUIUtils } from "../util.mjs";

import parseDA from "../../dicom/util/parseDA.mjs";
import parseTM from "../../dicom/util/parseTM.mjs";
import parseDT from "../../dicom/util/parseDT.mjs";

// отображение значений DICOM Web поля в DOM

class SomiUIDicomField {
  static ALL_VALUES = -1;

  // ссылка на класс поля
  #field;

  constructor(field) {
    this.#field = field;
  }

  get length() {
    return this.#field.length;
  }

  get field() {
    return this.#field;
  }

  render(pos = -1, locale) {
    let r = "";

    if (pos < 0) {
      const values = this.#field.values();
      if (!Array.isArray(values)) return r;

      if (values.length == 1) {
        return this.#render_value(values[0]);
      } else if (values.length > 1) {
        for (const v of values) {
          r += "<div>" + this.#render_value(v) + "</div>";
        }
        return r;
      } else return "";
    }

    return this.#render_value(this.#field.value(pos, ""));
  }

  #render_value(value, locale) {
    const pad = function (num, count = 2) {
      let c = num < 10 ? 1 : Math.ceil(Math.log10(num + 1));

      if (c >= count) return num + "";

      return "0".repeat(count - c) + num;
    };

    try {
      switch (this.#field.vr) {
        case "DT":
          const dicomDateTime = parseDT(value, true);
          value = pad(dicomDateTime.year, 4);
          if (dicomDateTime.month !== undefined) {
            value += "-" + pad(dicomDateTime.month, 2);
            if (dicomDateTime.day !== undefined) {
              value += "-" + pad(dicomDateTime.day, 2);
              if (dicomDateTime.hours !== undefined) {
                value += " " + pad(dicomDateTime.hours, 2);
                if (dicomDateTime.minutes !== undefined) {
                  value += ":" + pad(dicomDateTime.minutes, 2);
                  if (dicomDateTime.seconds !== undefined) {
                    value += ":" + pad(dicomDateTime.seconds, 2);
                    if (dicomDateTime.fractionalSeconds !== undefined) {
                      value += "." + dicomDateTime.fractionalSeconds;
                    }
                  }
                }
              }
            }
          }
          if (dicomDateTime.tzoffset !== undefined) {
            value += (dicomDateTime.tzoffset < 0 ? "-" : "+") + pad(dicomDateTime.tzoffset, 4);
          }
          break;
        case "DA":
          const dicomDate = parseDA(value, true);
          value = pad(dicomDate.year, 4);
          if (dicomDate.month !== undefined) {
            value += "-" + pad(dicomDate.month, 2);
            if (dicomDate.day !== undefined) {
              value += "-" + pad(dicomDate.day, 2);
            }
          }
          break;
        case "TM":
          const dicomTime = parseTM(value, true);
          value = pad(dicomTime.hours, 2);
          if (dicomTime.minutes !== undefined) {
            value += ":" + pad(dicomTime.minutes, 2);
            if (dicomTime.seconds !== undefined) {
              value += ":" + pad(dicomTime.seconds, 2);
            }
          }
          break;
      }
    } catch (error) {
      console.error(error);
    }
    return SomiUIUtils.encodeHTMLEntities(value);
  }
}

export { SomiUIDicomField };
