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
    this.next();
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
