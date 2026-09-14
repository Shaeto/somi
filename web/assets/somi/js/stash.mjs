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

class SomiStash {
  #sources = {};
  #listeners = {};

  constructor() {}

  init() {
    for (const id in this.#sources) {
      if ("init" in this.#sources[id])
        this.#sources[id].init();
    }
  }

  add(id, obj) {
    this.#sources[id] = obj;
  }

  get(id) {
    if (id in this.#sources) {
      return this.#sources[id];
    }
  }

  exists(id) {
    return id in this.#sources;
  }

  subscribe(event, listener, options) {
    if (!(event in this.#listeners)) {
      this.#listeners[event] = [];
    }
    this.#listeners[event].push({
      listener: listener,
      options: options,
    });
  }

  spawn(event, id, data) {
    if (event in this.#listeners) {
      this.#listeners[event].forEach((item) => {
        item["listener"](id, data);
      });
    }
  }
}

export { SomiStash };
