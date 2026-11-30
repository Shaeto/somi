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
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";

class Controller extends SomiUIControl {
  // базовый идентификатор элементов ввода данных скаляров
  #base_id;
  // свойства скаляров
  #scalars = [];
  // данные скаляров
  #data = {};

  constructor(base_id, scalars, options) {
    super(options);
    this.#base_id = base_id;
    this.#scalars = scalars;
  }

  init() {
    if (!super.init()) return false;
    this.#subscribe();
    return true;
  }

  submit() {
    // проходим по данным всех скаляров и
    // собираем информацию об реально изменённых пользователем
    this.#scalars.forEach((name, index) => {});
  }

  #subscribe() {
    this.#scalars.forEach((scalar, index) => {
      somi.properties.scalar(scalar.name).subscribe({
        onvalue: (value) => {
          const name = scalar.name;
          this.#load(name, value);
        },
        onset: (data) => {},
        onupdate: (data) => {},
      });
    });
  }

  #load(name, value) {
    if (!Object.hasOwn(name, this.#data)) {
      // сохраняем информацию о начальном значении скаляра
      this.#data[name] = { loaded: true, init_value: value };
    }
    const scalar_id = this.#base_id + "." + name;
    const scalar_controller = somi.controls.get(scalar_id);
    if (scalar_controller) {
      somi.stash.add(scalar_id, value);
      scalar_controller.load(value);
    } else SomiUIUtil.set(scalar_id, value);
  }
}

export { Controller };
