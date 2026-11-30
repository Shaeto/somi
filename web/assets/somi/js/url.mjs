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
    let u = this.base_url + "index.cgi";
    if (id === undefined) return u;

    u += "?w=" + encodeURIComponent(id);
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

  weasis(storage_uid, study_uid, token, authType = "Bearer") {
    // формируем базовый DICOM-RS путь до хранилища
    const dicom_rs_path = new URL(this.dicomrs(storage_uid), this.base_url);

    // Собираем полную команду Weasis с флагом -H для заголовка
    const commandArgs = `$dicom:rs -u "${dicom_rs_path}" -r "studyUID=${study_uid}" -H "Authorization: ${authType} ${token}"`;

    // Экранируем спецсимволы (\$, :, пробелы, кавычки) для безопасности URL
    const encodedCommand = encodeURIComponent(commandArgs);

    return `weasis://?${encodedCommand}`;
  }

  auth_userinfo() {
    return new URL("auth/userinfo", this.base_url);
  }
}

export { SomiUrl };
