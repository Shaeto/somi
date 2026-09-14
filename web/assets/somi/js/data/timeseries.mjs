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

// временные ряды

import { RationalNumber } from "../math/rational.mjs";

// класс работы с последовательностями временных интервалов и связанных с ними данных
// суммирует перекрывающиеся интервалы образуя единый последовательный временной ряд
class SomiDataTimeSeriesIntervals {
  #series = [];

  constructor() {}

  /** добавить новые интервальные данные
   * @param series - массив данных, элементы массива должны быть тройками чисел [начало интервала, конец интервала, значение]
   *                   либо должна быть предоставлена функция func для представления данных в виде троек
   * @param func   - опциональная функция которая вызывается для каждого значения массива series и должна возвращать массив троек чисел [[...]]
   */
  add(series, fget) {
    // intervals уже сортирован
    let intervals = this.#series;

    {
      let new_intervals = [];

      if (fget === undefined) {
        for (const d of series) {
          new_intervals.push([BigInt(d[0]), BigInt(d[1]), new RationalNumber(BigInt(d[2]), 1)]);
        }
      } else {
        for (let index = 0; index < series.length; index++) {
          const r = fget(series[index], series, index);

          if (r === undefined) break;

          if (r.length === 0)
            continue;

          for (const d1 of r) {
            new_intervals.push([BigInt(d1[0]), BigInt(d1[1]), new RationalNumber(BigInt(d1[2]), 1)]);
          }
        }
      }

      new_intervals.sort((a, b) => {
        if (a[0] < b[0]) return -1;
        if (a[0] > b[0]) return 1;
        return 0;
      });

      // теперь нужно вставить new_intervals в intervals, оба сортированы
      {
        let j = 0;
        for (let i = 0; i < new_intervals.length; i++) {
          for (; j < intervals.length; j++) {
            if (new_intervals[i][0] <= intervals[j][0]) break;
          }
          intervals.splice(j, 0, new_intervals[i]);
          if (j < intervals.length) j++;
        }
      }
    }

    // в intervals список интервалов [[ t1, t2, s ], ...] отсортированный по t1

    // ищем пересечения временных интервалов и устраняем их
    for (let i = 1; i < intervals.length; ) {
      const a = intervals[i - 1];
      const b = intervals[i];

      if (b[0] >= a[1]) {
        i++;
        continue;
      }

      // пересекаем
      let r = [];
      const al = new RationalNumber(a[1] - a[0], 1);
      const bl = new RationalNumber(b[1] - b[0], 1);

      if (b[0] > a[0]) r.push([a[0], b[0], a[2].multiply(new RationalNumber(b[0] - a[0], 1).divide(al))]);

      if (b[1] <= a[1]) {
        r.push([b[0], b[1], b[2].add(a[2].multiply(new RationalNumber(b[1] - b[0], 1).divide(al)))]);
        if (b[1] < a[1]) r.push([b[1], a[1], a[2].multiply(new RationalNumber(a[1] - b[1], 1).divide(al))]);
      } else {
        r.push([
          b[0],
          a[1],
          a[2]
            .multiply(new RationalNumber(a[1] - b[0], 1).divide(al))
            .add(b[2].multiply(new RationalNumber(a[1] - b[0], 1).divide(bl))),
        ]);
        r.push([a[1], b[1], b[2].multiply(new RationalNumber(b[1] - a[1], 1).divide(bl))]);
      }
      intervals.splice(i - 1, 2);

      // возвращаем результат в список
      let k = i - 1;
      for (let j = 0; j < r.length; j++) {
        for (; k < intervals.length; k++) {
          if (r[j][0] <= intervals[k][0]) break;
        }
        intervals.splice(k, 0, r[j]);
        if (k < intervals.length) k++;
      }
    }
    this.#series = intervals;
  }

  // получить точку начала всех интервалов
  get t0() {
    if (this.#series.length === 0) return undefined;
    return this.#series[0][0];
  }

  // получить точку окончания всех интервалов
  get t1() {
    if (this.#series.length === 0) return undefined;
    return this.#series.at(-1)[1];
  }

  get series() {
    return this.#series;
  }
}

export { SomiDataTimeSeriesIntervals };
