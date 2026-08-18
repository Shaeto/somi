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

class SomiUrl {
  #base_url;
  #wamp = "/wamp";
  #properties = "/api/properties";
  #assets = "/assets";
  #logout = "/logout.cgi";

  constructor(base_url) {
    this.#base_url = base_url;
  }

  get base_url() {
    if (this.#base_url === undefined) return "/";

    if (this.#base_url.at(-1) === "/") return this.#base_url;

    return this.#base_url + "/";
  }

  // функция генерации URL произвольного назначения
  // id - скаляр, params - хэш параметров { ... }
  url(uri, params) {
    let u = this.base_url + uri;

    if (params !== undefined) {
      const keys = Object.keys(params);
      if (keys.length) u += "?";
      for (let k of keys) {
        u += encodeURIComponent(k) + "=" + encodeURIComponent(params[k]);
      }
    }
    return u;
  }

  // функция генерации URL для вызова страницы построенной на основе визуального элемента по id и с указанием параметров
  // id - скаляр, params - хэш параметров { ... }
  page(id, params) {
    let u = this.base_url + "index.cgi?w=" + encodeURIComponent(id);

    if (params instanceof Object) {
      const wp = [];
      for (let p in params) wp.push(encodeURIComponent(p) + "=" + encodeURIComponent(params[p]));

      if (wp.length) u += "&wp=" + encodeURIComponent(wp.join("&"));
    }
    return u;
  }

  // функция генерации URL для вызова визуального элемента по id и с указанием параметров
  // результат исполнения возвращается без обвертки в страницу!
  // id - скаляр, идентификатор элемента
  // wparams - хэш параметров { ... } инициализации элемента
  // uparams - хэш дополнительных параметров URL

  widget(id, wparams, uparams) {
    let u = this.base_url + "widget.cgi?w=" + encodeURIComponent(id);

    if (wparams instanceof Object) {
      const wp = [];
      for (let p in wparams) wp.push(encodeURIComponent(p) + "=" + encodeURIComponent(wparams[p]));

      if (wp.length) u += "&wp=" + encodeURIComponent(wp.join("&"));
    }

    if (uparams instanceof Object) {
      for (let p in uparams) u += "&" + encodeURIComponent(p) + "=" + encodeURIComponent(uparams[p]);
    }
    return u;
  }

  // функция генерации URL для вызова контроллера по id и с указанием параметров
  // id - скаляр, params - хэш параметров { ... }
  call(id, params) {
    let u = this.base_url + "call.cgi?w=" + encodeURIComponent(id);

    if (params instanceof Object) {
      for (let p in params) u += "&" + encodeURIComponent(p) + "=" + encodeURIComponent(params[p]);
    }
    return u;
  }

  // функция генерации URL для обращения к свойству
  property(name) {
    return new URL(this.#properties + "/" + encodeURIComponent(name), this.base_url);
  }

  // функция генерации URL для обращения к СОМИ-WAMP маршрутизатору
  wamp() {
    const wssUrl = new URL(this.#wamp, this.base_url);
    wssUrl.protocol = "wss:";
    return wssUrl.href;
  }

  // функция генерации URL для загрузки ресурса
  asset(uri) {
    return new URL(this.#assets + "/" + uri, this.base_url);
  }

  // функция генерации URL для перехода на страницу приложения
  // id - идентификатор приложения, params - хэш параметров { ... }
  app(id, params) {
    let u = this.base_url + "index.cgi?app=" + encodeURIComponent(id);

    if (params instanceof Object) {
      for (let p in params) u += "&" + encodeURIComponent(p) + "=" + encodeURIComponent(params[p]);
    }
    return u;
  }

  get logout() {
    return new URL(this.#logout, this.base_url);
  }

  dicomrs(storage_uid) {
    if (storage_uid !== undefined && storage_uid !== null && storage_uid.length)
      return "/api/storages/" + encodeURIComponent(storage_uid) + "/rs";
    return "/api/rs";
  }

  qidors_studies(storage_uid) {
    return this.dicomrs(storage_uid) + "/studies";
  }

  qidors_series(storage_uid, study_uid) {
    return this.dicomrs(storage_uid) + "/studies/" + encodeURIComponent(study_uid) + "/series";
  }

  delow(storage_uid, study_uid) {
    return this.dicomrs(storage_uid) + "/studies/" + encodeURIComponent(study_uid);
  }

  workitems(storage_uid, workitem_uid) {
    if (workitem_uid === undefined) return this.dicomrs(storage_uid) + "/workitems";
    return this.dicomrs(storage_uid) + "/workitems/" + encodeURIComponent(workitem_uid);
  }

  study_tracking(storage_uid, study_uid) {
    return this.dicomrs(storage_uid) + "/studies/" + encodeURIComponent(study_uid) + "/tracking";
  }
}

export { SomiUrl };
