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

import parseDA from "./parseDA.mjs";
import parseTM from "./parseTM.mjs";

/**
 * Parses a DT formatted string into a Javascript object
 * @param {string} date a string in the DA VR format
 * @param {boolean} [validate] - true if an exception should be thrown if the date is invalid
 * @returns {*} Javascript object with properties year, month, day, hours, minutes, seconds, tzoffset or undefined if not present or not valid
 */
export default function parseDT(datetime, validate) {
  let match;

  if (datetime && (match = datetime.match(/^(\d{4,14}|\d{4,14}\.\d{1,6})([\+\-]\d{4})?\w*$/))) {
    let dt;

    const da = parseDA(match[1].substring(0, 8), validate);
    if (!da) return undefined;

    dt = da;
    if (match[1].length > 8) {
      const tm = parseTM(match[1].substring(8, 21), validate);
      if (!tm) return undefined;
      Object.assign(dt, tm);
    }

    if (match[2] && match[2].length) {
      const tzoffset = parseInt(match[2], 10);
      if (validate && (tzoffset < -1200 || tzoffset > 1400)) {
        throw `invalid DT '${datetime}'`;
      }
      dt.tzoffset = tzoffset;
    }
    return dt;
  }

  if (validate) {
    throw `invalid DT '${datetime}'`;
  }

  return undefined;
}
