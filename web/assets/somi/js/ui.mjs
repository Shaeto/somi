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
