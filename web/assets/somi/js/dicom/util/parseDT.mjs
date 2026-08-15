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
