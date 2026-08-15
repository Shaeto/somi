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

import { SomiUrl } from "./url.mjs";
import { SomiHTTPData } from "./data.mjs";

// класс обращения (по url) к коду размещенному на стороне сервера
class SomiController extends SomiHTTPData {
  #url;

  constructor(auth, url, options) {
    super(auth, options);
    this.#url = url;
  }

  next(value) {
    if (value !== undefined) {
      return super.next(value);
    }

    let req = {
      method: "GET",
      url: this.#url,
    };

    this.request(req).then(
      (data) => {
        const response = JSON.parse(data);
        super.next(response);
      },
      (error) => {
        this.error(error);
      },
    );
  }
}

// коллекция объектов типа SomiController
class SomiControllers {
  #base_url;
  #auth;
  #controllers = new Map();

  constructor(auth, base_url, options) {
    this.#base_url = base_url;
    this.#auth = auth;
  }

  controller(url) {
    if (this.#controllers.has(url)) return this.#controllers.get(url);

    const obj = new SomiController(
      this.#auth,
      new URL(url, this.#base_url),
    );
    this.#controllers.set(url, obj);

    return obj;
  }

  call(id, params) {
    return this.controller(new SomiUrl(this.#base_url).call(id, params));
  }
}

export { SomiController, SomiControllers };
