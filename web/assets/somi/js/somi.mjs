/*!
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://apache.org
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

import { SomiAuth } from "./auth.mjs";
import { SomiClient } from "./client.mjs";
import { SomiStash } from "./stash.mjs";
import { SomiProperties } from "./property.mjs";
import { SomiControllers } from "./controller.mjs";
import { SomiUIRegistry } from "./ui.mjs";
import { SomiLocale } from "./locale.mjs";
import { SomiUrl } from "./url.mjs";

class SomiApplication {
  // экземпляр класса обеспечения запросов корректными признаками авторизованной сущности
  #auth;

  // базовая ссылка до узлов приложения
  #base_url;

  // экземпляр класса обеспечивающего СОМИ Pub/Sub
  #client;

  // реестр источников произвольных данных
  #stash;

  // реестр конфигурационных свойств продукта
  #properties;

  // реестр контроллеров административного UI
  #controllers;

  // реестр экземпляров классов визуальных элементов
  #ui_registry;

  // идентификатор языка и региона интерфейса
  #locale;

  constructor(access_token, base_url) {
    this.#base_url = base_url;
    this.#locale = new SomiLocale(this.#base_url);
    this.#auth = new SomiAuth(access_token);
    this.#stash = new SomiStash();
    this.#ui_registry = new SomiUIRegistry();
    this.#client = new SomiClient(access_token, base_url, "somi.");
    this.#properties = new SomiProperties(this.#auth, base_url, { client: this.#client });
    this.#controllers = new SomiControllers(this.#auth, base_url);
  }

  init() {
    this.#ui_registry.init();
    this.#stash.init();
    this.#client.init();
  }

  get base_url() {
    return this.#base_url;
  }

  get url() {
    return new SomiUrl(this.#base_url);
  }

  get properties() {
    return this.#properties;
  }

  get controllers() {
    return this.#controllers;
  }

  get controls() {
    return this.#ui_registry;
  }

  get stash() {
    return this.#stash;
  }

  get auth() {
    return this.#auth;
  }

  get client() {
    return this.#client;
  }

  get locale() {
    return this.#locale;
  }

  // сборщик мусора
  gc() {
    if (this.#ui_registry)
      this.#ui_registry.gc();
  }
}

export { SomiApplication };
