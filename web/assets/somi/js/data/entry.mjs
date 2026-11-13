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

// базовый класс для записи данных, используется в UI
class SomiDataEntry {
  rec = {};

  #permissions;

  constructor(rec) {
    if (rec !== undefined && rec !== null) {
      this.rec = rec;
    }
    this.permissions();
  }

  // обновляем существующие поля записи
  update(new_rec, onupdate) {
    // проходим по списку обновлённых полей
    for (const key of Object.keys(new_rec)) {
      // такое уже было в исходной записи ?
      if (key in this.rec) {
        // да, обновляем
        if (typeof onupdate === "function") onupdate(key, this.rec[key], new_rec[key]);
        this.rec[key] = new_rec[key];
      }
    }
  }

  permissions() {
    this.#permissions = {};
  }

  readAllowed(name, value) {
    if (value === undefined)
      return (name in this.#permissions) ? this.#permissions[name].read : false;
    if (name in this.#permissions) {
        this.#permissions[name].read = value ? true : false;
    } else {
        this.#permissions[name] = { read: value ? true : false };
    }
  }

  writeAllowed(name, value) {
    if (value === undefined)
      return (name in this.#permissions) ? this.#permissions[name].write : false;
    if (name in this.#permissions) {
        this.#permissions[name].write = value ? true : false;
    } else {
        this.#permissions[name] = { write: value ? true : false };
    }
  }

  createAllowed(name, value) {
    if (value === undefined)
      return (name in this.#permissions) ? this.#permissions[name].create : false;
    if (name in this.#permissions) {
        this.#permissions[name].create = value ? true : false;
    } else {
        this.#permissions[name] = { create: value ? true : false };
    }
  }
}

export { SomiDataEntry };
