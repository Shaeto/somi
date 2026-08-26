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
import { SomiWampTopic } from "./wamp/topic.mjs";
import { SomiObservable } from "./subscription.mjs";

class SomiClientSubscription extends SomiObservable {
  constructor() {
    super();
  }
}

// клиент для получения событий обновления данных СОМИ
class SomiClient {
  // значение используемое для WAMP ticket аутентификации
  #access_token;
  // сетевой адрес WAMP маршрутизатора
  #wamp_url;
  // префикс для имён тем свойств конфигурации
  #prefix_props;
  // список подписок на события по темам
  #subs = new Map();
  // экземпляр WAMP клиента
  #wamp;

  constructor(access_token, base_url, prefix_props) {
    this.#access_token = access_token;
    this.#wamp_url = new SomiUrl(base_url).wamp();
    this.#prefix_props = prefix_props;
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
        // подключение совершено, оформляем подписки
        this.#resubscribe();
      })
      .catch((error) => {
        console.error(error);
      })
      .finally(() => {
        console.log("Операция завершена.");
      });
  }

  // подписаться на события таблицы свойств и
  // отправлять их observable
  table(name, observable) {
    const topic = this.#prefix_props + SomiWampTopic.table(name);
    if (this.#subs.has(topic)) return this.#subs.get(topic).event_sub;

//    const event_sub = new SomiClientSubscription();
    const event_sub = observable;
    const wamp_sub = this.#wamp_subscribe(topic);
    this.#subs.set(topic, { event_sub: event_sub, wamp_sub: wamp_sub });

    return event_sub;
  }

  #wamp_subscribe(topic, observable) {
    if (this.#wamp === undefined) return null;

    return this.#wamp.subscribe(topic, (eventData) => {
      console.log("Received event:", eventData);
      if (observable !== undefined) {
          observable.event("on" + eventData.argsList[0], eventData.argsList[1]);
      }
    });
  }

  #resubscribe() {
    for (const [topic, sub] of this.#subs) {
      if (sub.wamp_sub === null) {
        sub.wamp_sub = this.#wamp_subscribe(topic, sub.event_sub);
      }
    }
  }
}

export { SomiClient };
