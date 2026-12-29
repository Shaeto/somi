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
import { SomiViewUnit } from "#somi/view.mjs";

// управляющий класс отображения значения скаляра в элементе <output>
class SomiScalarUIOutput extends SomiUIControl {
  // идентификатор целевого HTML элемента для вывода значения
  #ctrl_id;
  // имя скаляра
  #name;
  // тип данных значения
  #value_type;
  // единицы измерения значения
  #value_units;
  // значение
  #value = 0.0;

  constructor(ctrl_id, name, value_type, value_units, options) {
    super(options);

    this.#ctrl_id = ctrl_id;
    this.#name = name;
    this.#value_type = value_type;
    this.#value_units = value_units;
  }

  init() {
    if (!super.init()) return false;

    somi.properties.scalar(this.#name).subscribe({
      onvalue: (value) => {
        this.load(value);
      },
      onset: (data) => {
        this.load(data.value);
      },
      onupdate: (data) => {
        this.load(data.value);
      },
    });
    return true;
  }

  load(value) {
    this.#value = Number(value);
    this.next(this.#value);
    this.#show_value();
  }

  #show_value() {
    const ctrl = document.getElementById(this.#ctrl_id);
    if (this.#value_units === "bytes") {
      ctrl.value = SomiViewUnit.datasize(this.#value, somi.locale, this.#value_type === 'number' ? 2 : 1);
    } else {
      ctrl.value = this.#value.toFixed(this.#value_type === 'number' ? 1 : 0);
    }
  }
}

export { SomiScalarUIOutput };
