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
import { SomiUIControl } from "#somi/control.mjs";
import { SomiUIUtil } from "#somi/ui/util.mjs";
import { SomiDataUtil } from "#somi/data/util.mjs";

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
    /*
    const scalar_controller = somi.controls.get(scalar_id);
    if (scalar_controller) {
    } else {
      const elem = document.getElementById(scalar_id);
      if (elem != null) {
      }
    }
*/
  }

  #subscribe() {
    this.#scalars.forEach((scalar, index) => {
      somi.properties.scalar(scalar.name).subscribe({
        onvalue: (value) => {
          // первичное значение
          const name = scalar.name;
          this.#load(name, value);
        },
        onset: (data) => {
          // пришло новое значение
          const name = scalar.name;
          this.#load(name, data.value);
        },
        onupdate: (data) => {},
      });
    });
  }

  // метод реакции на поступление значение скаляра из хранилища
  #load(name, value) {
    if (!Object.hasOwn(this.#data, name)) {
      // сохраняем информацию о начальном значении скаляра
      this.#data[name] = { loaded: true, init_value: value };
    } else {
      const props = this.#data[name];
      if (this.#user_changed(name)) {
        // пользователь уже поменял значение, выходим ничего не трогая
        // TODO: уведомить ? проверить ?
        return;
      }
    }
    const scalar_id = this.#base_id + "." + name;
    const scalar_controller = somi.controls.get(scalar_id);
    if (scalar_controller) {
      somi.stash.add(scalar_id, value);
      scalar_controller.load(value);
    } else SomiUIUtil.set(scalar_id, value);
  }

  // проверяет было ли изменено пользователем значение
  #user_changed(name) {
    if (!Object.hasOwn(this.#data, name))
      // считаем что нет если значение еще даже не загружено из хранилища
      return false;
    const props = this.#data[name];
    if (props.init_value === undefined) return false;
    return !SomiDataUtil.deepEqual(props.init_value, this.#current_value(name));
  }

  // уведомляем пользователя о списке предстоящих изменений
  #user_notification() {
  }

  // текущее значение установленное в UI
  #current_value(name) {
    const scalar_id = this.#base_id + "." + name;
    return SomiUIUtil.get(scalar_id);
  }
}

export { Controller };
