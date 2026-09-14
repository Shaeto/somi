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

// класс для работы с рациональными числами

class RationalNumber {
  constructor(numerator, denominator) {
    this.numerator = BigInt(numerator);
    this.denominator = BigInt(denominator);
  }

  // Метод для нахождения наибольшего общего делителя (НОД)
  #gcd(a, b) {
    while (b !== 0n) {
      let temp = b;
      b = a % b;
      a = temp;
    }
    return a;
  }

  // Метод для сокращения дроби
  simplify() {
    const commonDivisor = this.#gcd(
      this.numerator < 0n ? -this.numerator : this.numerator,
      this.denominator < 0n ? -this.denominator : this.denominator,
    );
    this.numerator /= commonDivisor;
    this.denominator /= commonDivisor;
    return this;
  }

  // Сложение
  add(otherRational) {
    const newNumerator = this.numerator * otherRational.denominator + otherRational.numerator * this.denominator;
    const newDenominator = this.denominator * otherRational.denominator;
    return new RationalNumber(newNumerator, newDenominator).simplify();
  }

  // Вычитание
  subtract(otherRational) {
    const newNumerator = this.numerator * otherRational.denominator - otherRational.numerator * this.denominator;
    const newDenominator = this.denominator * otherRational.denominator;
    return new RationalNumber(newNumerator, newDenominator).simplify();
  }

  // Умножение
  multiply(otherRational) {
    const newNumerator = this.numerator * otherRational.numerator;
    const newDenominator = this.denominator * otherRational.denominator;
    return new RationalNumber(newNumerator, newDenominator).simplify();
  }

  // Деление
  divide(otherRational) {
    const newNumerator = this.numerator * otherRational.denominator;
    const newDenominator = this.denominator * otherRational.numerator;
    return new RationalNumber(newNumerator, newDenominator).simplify();
  }

  // Представление в виде строки
  toString() {
    return `${this.numerator}/${this.denominator}`;
  }

  // Представление в виде вещественного числа (строка!)
  toDecimal(frac_digits = 3) {
    if (this.denominator == 1)
      return this.numerator.toString();

    const base = 10n;
    const digits = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9"];

    if (this.denominator == 0) {
      return this.numerator == 0 ? "NA" : "Inf";
    }
    let n = this.numerator / this.denominator;
    let m = this.numerator % this.denominator;
    let s = "";
    while (n > 0) {
      const c = digits[n % base];
      s = c + s;
      n = n / base;
    }
    if (s.length == 0) {
      s = "0";
    }

    if (m > 0) {
      s += ".";
      let a = [];
      for (let f = 0; f < frac_digits; f++) {
        m *= base;
        const c = digits[(m / this.denominator) % base];
        m %= this.denominator;
        s += c;
        if (m == 0) break;
      }
    }
    return s;
  }
}

export { RationalNumber };
