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

import { SomiObservableValue } from "./subscription.mjs";

// базовый класс для хранилища данных
class SomiData extends SomiObservableValue {
  // атрибут указывающий на то что мы хотим запретить изменение данных
  #readonly = 0;
  constructor(value, options = {}) {
    super(value);
    if ("readonly" in options) this.#readonly = options["readonly"] ? 1 : 0;
  }

  init() {}

  is_readonly() {
    return this.#readonly != 0;
  }

  submit() {}
}

class SomiHTTPData extends SomiData {
  #auth;
  #inprogress;

  constructor(auth, options) {
    super(undefined, options);

    this.#auth = auth;
  }

  // возвращает обещание выполнить http запрос
  request(req) {
    return new Promise((resolve, reject) => {
      let xhr = new XMLHttpRequest();
      xhr.open(req.method || "GET", req.url);
      if (req.headers) {
        Object.keys(req.headers).forEach((key) => {
          xhr.setRequestHeader(key, req.headers[key]);
        });
      }
      if (this.#auth !== undefined) this.#auth.beforeSend(xhr);
      xhr.onload = () => {
        this.#inprogress = false;
        if (xhr.status >= 200 && xhr.status < 300) {
          resolve(xhr.response);
        } else {
/*
          if (xhr.status == 401) {
            // страшное дело но пока вот так
            if ("logout" in somi)
              somi.logout();
            return;
          }
*/
          if (xhr.responseType === "json") {
            if ("error" in xhr.response) reject({ status: xhr.status, response: xhr.response["error"] });
            return;
          } else {
            const response = JSON.parse(xhr.response);
            if ("error" in response) {
              reject({ status: xhr.status, response: response["error"] });
              return;
            }
          }
          reject({ status: xhr.status, response: xhr.statusText });
        }
      };
      xhr.onerror = (event) => {
        this.#inprogress = false;
        reject({ status: xhr.status, response: xhr.statusText });
      };
      this.#inprogress = true;
      xhr.send(req.body);
    });
  }

  get auth() {
    return this.#auth;
  }

  get inprogress() {
    return this.#inprogress;
  }
}

export { SomiData, SomiHTTPData };
