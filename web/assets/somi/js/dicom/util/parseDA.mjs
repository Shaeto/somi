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

// based on https://github.com/cornerstonejs/dicomParser/blob/master/src/util/parseDA.js
function daysInMonth(m, y) {
  // m is 0 indexed: 0-11
  switch (m) {
    case 2:
      return (y % 4 == 0 && y % 100) || y % 400 == 0 ? 29 : 28;
    case 9:
    case 4:
    case 6:
    case 11:
      return 30;
    default:
      return 31;
  }
}

function isValidDate(d, m, y) {
  // make year is a number
  if (isNaN(y)) {
    return false;
  }

  return (m === undefined || (m > 0 && m <= 12)) && (d === undefined || (d > 0 && d <= daysInMonth(m, y)));
}

/**
 * Parses a DA formatted string into a Javascript object
 * @param {string} date a string in the DA VR format
 * @param {boolean} [validate] - true if an exception should be thrown if the date is invalid
 * @returns {*} Javascript object with properties year, month and day or undefined if not present or not 8 bytes long
 */
export default function parseDA(date, validate) {
  if (date && date.length >= 4) {
    // must at least have YYYY
    var yyyy = parseInt(date.substring(0, 4), 10);
    var mm = date.length > 4 ? parseInt(date.substring(4, 6), 10) : undefined;
    var dd = date.length > 6 ? parseInt(date.substring(6, 8), 10) : undefined;

    if (validate) {
      if (isValidDate(dd, mm, yyyy) !== true) {
        throw `invalid DA '${date}'`;
      }
    }

    return {
      year: yyyy,
      month: mm,
      day: dd,
    };
  }
  if (validate) {
    throw `invalid DA '${date}'`;
  }

  return undefined;
}
