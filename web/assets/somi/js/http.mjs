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

class SomiHTTPrequest {
  #auth;

  constructor(auth) {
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
        if (xhr.status >= 200 && xhr.status < 300) {
          resolve(xhr.response);
        } else {
          if (xhr.responseType === "json") {
            if ("error" in xhr.response) reject({ status: xhr.status, response: xhr.response["error"] });
            return;
          } else {
            if (xhr.responseText === null) {
              try {
                const response = JSON.parse(xhr.response);
                if ("error" in response) {
                  reject({ status: xhr.status, response: response["error"] });
                  return;
                }
              } catch (err) {}
            }
          }
          reject({ status: xhr.status, response: xhr.statusText });
        }
      };
      xhr.onerror = (event) => {
        reject({ status: xhr.status, response: xhr.statusText });
      };
      xhr.send(req.body);
    });
  }

  get auth() {
    return this.#auth;
  }
}

export { SomiHTTPrequest };
