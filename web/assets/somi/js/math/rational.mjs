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
