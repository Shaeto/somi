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
