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

import { somi } from "#somi/somiweb.mjs";
import { SomiObservableValue } from "./subscription.mjs";

// общие классы и методы управляющих элементов

// базовый класс для UI элементов
class SomiUIControl extends SomiObservableValue {
  // опциональный идентификатор
  #id;
  // атрибут указывающий на то что мы хотим запретить изменение данных
  #readonly = false;
  // атрибут указывающий на абсолютную необходимость данных
  #required = false;
  // флаг состояния инициализации
  #initialized = false;

  // опциональные свойства объекта
  #options = {};

  constructor(options) {
    super();

    if (options !== undefined && options !== null) {
      this.#readonly = "readonly" in options ? options["readonly"] : false;
      this.#required = "required" in options ? options["required"] : false;
      if ("id" in options) this.#id = options.id;
      this.#options = options;
    }
  }

  init() {
    if (this.#initialized) return false;

    this.#initialized = true;
    return true;
  }

  is_readonly() {
    return this.#readonly;
  }

  is_required() {
    return this.#required;
  }

  get id() {
    return this.#id;
  }

  set id(value) {
    this.#id = value;
  }

  option(name, value) {
    if (value != null) {
      this.#options[name] = value;
      return this;
    }

    if (this.#options == null)
      return undefined;
    return this.#options[name];
  }

  // установка фокуса пользовательского ввода на элемент
  focus() {
    return this;
  }

  // проверка верности содержимого элемента
  checkValidity() {
    return true;
  }
}

export { SomiUIControl };
