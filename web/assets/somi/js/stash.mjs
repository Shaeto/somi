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
