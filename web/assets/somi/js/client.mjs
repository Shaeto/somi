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

import { Wampy } from "wampy";
import { SomiUrl } from "./url.mjs";

// клиент для получения событий обновления данных СОМИ
class SomiClient {
  // значение используемое для WAMP ticket аутентификации
  #access_token;
  // сетевой адрес WAMP маршрутизатора
  #wamp_url;
  // экземпляр WAMP клиента
  #wamp;

  constructor(access_token, base_url) {
    this.#access_token = access_token;
    this.#wamp_url = new SomiUrl(base_url).wamp();
  }

  init() {
    this.connect();
  }

  connect() {
    this.#wamp = new Wampy({
      realm: "somi",
      authid: "somi-admin",
      authmethods: ["ticket"],
      onChallenge: (method, extra) => {
        if (method === "ticket") {
          return this.#access_token;
        }
      },
    });

    this.#wamp
      .connect(this.#wamp_url)
      .then((result) => {
        console.log(result);
      })
      .catch((error) => {
        console.error(error);
      })
      .finally(() => {
        console.log("Операция завершена.");
      });
  }
}

export { SomiClient };
