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
    this.#scalars.forEach((scalar, index) => {
      this.#data[scalar.name] = { index: index, loaded: false };
    });
  }

  init() {
    if (!super.init()) return false;
    this.#subscribe();
    return true;
  }

  submit() {
    const changed_scalars = [];
    // проходим по данным всех скаляров и
    // собираем информацию об реально изменённых пользователем
    this.#scalars.forEach((scalar, index) => {
      if (this.#user_changed(scalar.name)) {
        changed_scalars.push(index);
      }
    });
    if (changed_scalars.length === 0) {
      somi.home.goto();
      return;
    }
    this.#user_notification(changed_scalars).then((confirmed) => {
      if (confirmed) {
        this.#submit_all(changed_scalars);
        somi.home.goto();
      }
    });
  }

  // инициирует запись всех параметров по списку и дожидается окончания
  async #submit_all(indexes) {
    const promises = [];

    for (const index of indexes) {
      promises.push(this.#submit_scalar(index));
    }

    const results = await Promise.all(promises);
  }

  // возвращает обещание записи
  #submit_scalar(index) {
    const name = this.#scalars[index].name;
    const value = this.#normalizeInput(name, this.#current_value(name));

    return somi.properties.scalar(name).set(value);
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
    const props = this.#data[name];
    if (!props.loaded) {
      // сохраняем информацию о начальном значении скаляра
      props.loaded = true;
      props.init_value = value;
    } else {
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

  // нормализация значения из поля ввода до типа свойства
  #normalizeInput(name, formValue) {
    const props = this.#data[name];
    const scalar_type = this.#scalars[props.index].type;
    if (scalar_type === "object" || scalar_type === "array") {
      return formValue;
    }

    if (scalar_type === "string") {
      return String(formValue);
    }

    if (typeof formValue === "string") {
      const trimmed = formValue.trim();

      if (scalar_type === "number" || scalar_type === "integer") {
        if (trimmed === "") return null;
        const parsed = Number(trimmed.replace(",", "."));
        return Number.isFinite(parsed) ? parsed : trimmed;
      }

      if (scalar_type === "boolean") {
        if (trimmed === "true") return true;
        if (trimmed === "false") return false;
      }
      return trimmed;
    }

    if (scalar_type === "number") return Number(formValue);

    if (scalar_type === "integer") return Integer(formValue);

    if (scalar_type === "boolean") return Boolean(formValue);

    return formValue;
  }

  // проверяет было ли изменено пользователем значение
  #user_changed(name) {
    if (!Object.hasOwn(this.#data, name))
      // считаем что нет если значение еще даже не загружено из хранилища
      return false;
    const props = this.#data[name];
    if (props.init_value === undefined) return false;
    const curr_value = this.#normalizeInput(name, this.#current_value(name));
    return !SomiDataUtil.deepEqual(props.init_value, curr_value);
  }

  // уведомляем пользователя о списке предстоящих изменений
  #user_notification(indexes) {
    const columns = [
      {
        title: somi.locale.gettext("Parameter Name"),
        render: function (entry) {
          return entry;
        },
      },
    ];
    const entries = [];
    for (let i = 0; i < indexes.length; i++) {
      entries.push(this.#scalars[indexes[i]].title);
    }

    // обещаем сообщить вызывающему когда пользователь отреагирует
    return somi.notification.show({
      titleIcon: "exclamation-triangle",
      title: somi.locale.gettext("Confirm modification"),
      btn1_text: somi.locale.gettext("Confirm"),
      btn2_text: somi.locale.gettext("Cancel"),

      table: {
        columns: columns,
        data: entries,
        description: somi.locale
          .ngettext("You will change one parameter", "You will change %d parameters", entries.length)
          .replace("%d", entries.length),
      },
    });
  }

  // текущее значение установленное в UI
  #current_value(name) {
    const scalar_id = this.#base_id + "." + name;
    return SomiUIUtil.get(scalar_id);
  }
}

export { Controller };
