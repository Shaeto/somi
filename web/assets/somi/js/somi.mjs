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

import { SomiAuth } from "./auth.mjs";
import { SomiClient } from "./client.mjs";
import { SomiStash } from "./stash.mjs";
import { SomiProperties } from "./property.mjs";
import { SomiControllers } from "./controller.mjs";
import { SomiUIRegistry } from "./ui.mjs";
import { SomiLocale } from "./locale.mjs";
import { SomiUrl } from "./url.mjs";
import { SomiHTTPrequest } from "./http.mjs";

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

  // вызывается когда само приложение, окружающая среда
  // и минимально необходимые ресурсы уже загружены
  init() {
    this.#client.init();
    this.#ui_registry.init();
    this.#stash.init();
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

  // обещание выполнения произвольного запроса
  request(req) {
    return new SomiHTTPrequest(this.auth).request(req);
  }
}

export { SomiApplication };
