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

import { SomiSubscription } from "./subscription.mjs";

// реестр UI контроллеров
class SomiUIRegistry {
  #initialized = false;
  #registry = {};

  constructor() {}

  add(id, obj, params) {
    if (id in this.#registry) {
      // это возможно если подписчики появились раньше
      this.#registry[id].ctrl = obj;
    } else {
      this.#registry[id] = { ctrl: obj, subscriptions: new Map(), next_sub_id: 0 };
    }

    if (params instanceof Object) {
      // gcid: X указывает нашему сборщику мусора что экземпляр нужно удалять
      // если в документе отсутствует элемент с идентификатором X
      if ("gcid" in params && params["gcid"]) {
        this.#registry[id].gcid = params["gcid"];
      }
    }

    if (this.#initialized) {
      this.#init_control(id);
    }
  }

  // сборщик мусора, удаляет из реестра экземпляры классов по факту исчезновения из DOM связанных с ними элементов
  gc() {
    if (!this.#initialized)
      return;

    let list = [];
    for (const id in this.#registry) {
      const p = this.#registry[id];
      if ("gcid" in p && (document.getElementById(p["gcid"]) === null)) {
        list.push(id);
      }
    }

    for (const id of list) {
       this.remove(id);
    }
  }

  remove(id) {
    if (id in this.#registry)
      delete this.#registry[id];
    return this;
  }

  init() {
    this.#initialized = true;
    for (const id in this.#registry) {
      this.#init_control(id);
    }
    return true;
  }

  get(id) {
    if (id in this.#registry) {
      return this.#registry[id].ctrl;
    }
  }

  // подписка на события происходящие с контроллером визуального элемента
  // разрешено подписываться до факта появления объекта в системе
  subscribe(id, events) {
    let p;

    if (id in this.#registry) {
      p = this.#registry[id];
    } else {
      p = { ctrl: null, subscriptions: new Map(), next_sub_id: 0 };
      this.#registry[id] = p;
    }

    const idx = p.next_sub_id++;
    p.subscriptions.set(idx, events);
    return new SomiSubscription(() => this.unsubscribe(id, idx));
  }

  unsubscribe(ctrl_id, sub_id) {
    if (ctrl_id in this.#registry) {
      this.#registry[ctrl_id].subscriptions.delete(sub_id);
    }
  }

  #init_control(id) {
    const p = this.#registry[id];
    if (!p || !p.ctrl) return;
    p.ctrl.init();

    p.subscriptions.forEach((f) => {
      if ("oninit" in f) f.oninit(id, p.ctrl);
    });
  }
}

export { SomiUIRegistry };
