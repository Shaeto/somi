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

class SomiDataUtil {
  constructor() {}

  // Сравнение любых двух значений с глубоким обходом объектов (и массивов)
  static deepEqual(a, b) {
    // Строгое равенство и корректная обработка NaN
    if (Object.is(a, b)) return true;

    // Если хотя бы одно значение не объект или равно null — они не равны
    if (typeof a !== "object" || a === null || typeof b !== "object" || b === null) {
      return false;
    }

    // Массив и обычный объект не равны друг другу
    const isArrayA = Array.isArray(a);
    const isArrayB = Array.isArray(b);
    if (isArrayA !== isArrayB) return false;

    // Сравнение массивов по длине и порядку элементов
    if (isArrayA && isArrayB) {
      if (a.length !== b.length) return false;
      return a.every((item, index) => deepEqual(item, b[index]));
    }

    // Сравнение объектов по ключам и вложенным значениям (порядок ключей не важен)
    const keysA = Object.keys(a);
    const keysB = Object.keys(b);
    if (keysA.length !== keysB.length) return false;

    return keysA.every((key) => Object.prototype.hasOwnProperty.call(b, key) && deepEqual(a[key], b[key]));
  }
}

export { SomiDataUtil };
