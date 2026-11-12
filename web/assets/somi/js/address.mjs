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

// класс работы с адресами устройств
class SomiAddress {
  #protocol;
  #userinfo;
  #hostname;
  #port;
  #path;
  #query;
  #fragment;

  constructor(url) {
    if (url === undefined || url === null) return;

    if (url instanceof SomiAddress) {
      this.#protocol = url.protocol;
      this.#userinfo = url.userinfo;
      this.#hostname = url.hostname;
      this.#port = url.port;
      this.#path = url.path;
      this.#query = url.query;
      this.#fragment = url.fragment;
      return;
    }

    // выделяем схему
    let regExp = /:/;
    let index = url.search(regExp);
    if (index < 0) throw new TypeError("Wrong schema");

    const schema_ = url.substring(0, index);

    regExp = /^(?:[a-z0-9\-]+|\*)$/;
    if (schema_.match(regExp) == null) throw new TypeError("Wrong schema");

    let s = url.substring(index + 1);
    let authority_;

    // есть authority ?
    if (s.startsWith("//")) {
      s = s.substring(2);

      // ищем начало пути
      regExp = /\//;
      index = s.search(regExp);
      if (index < 0) {
        authority_ = s;
        s = "";
      } else {
        authority_ = s.substring(0, index);
        s = s.substring(index);
      }
    }

    let path_;

    if (s.length) {
      // ищем конец пути
      regExp = /[\?#]/;
      index = s.search(regExp);
      if (index < 0) {
        path_ = s;
        s = "";
      } else {
        path_ = s.substring(0, index);
        s = s.substring(index);
      }
    }

    let query_;

    if (s.length && s[0] === "?") {
      // ищем конец query
      regExp = /[#]/;
      index = s.search(regExp);
      if (index < 0) {
        query_ = s.substring(1);
        s = "";
      } else {
        query_ = s.substring(1, index);
        s = s.substring(index);
      }
    }

    let fragment_;

    if (s.length && s[0] === "#") {
      fragment_ = s.substring(1);
    }

    this.#protocol = schema_;
    this.#path = path_;
    this.#query = query_;
    this.#fragment = fragment_;

    if (authority_ !== undefined && authority_.length) {
      // разбираем authority - username@hostname:port
      // hostname - полный IPv6 в обязательных квадратных скобках
      // или IPv4-адрес (c опт префиксом ::ffff:) или DNS/доменное имя
      regExp = /^((([a-z0-9\-]+)(:([a-z0-9\-]+))?)@)?((\[[a-f0-9:\.]+\])|(?:::ffff:)?(?:\d{1,3}\.){3}\d{1,3}|[a-z0-9\-]+(\.[a-z0-9\-]+)*|\*)(:(\d+|\*))?$/i;
      const result = regExp.exec(authority_);
      if (result === null) throw new TypeError("Wrong authority");

      this.#userinfo = result[2];
      this.#hostname = result[6];
      this.#port = result[10];
    }
  }

  get protocol() {
    return this.#protocol;
  }

  set protocol(value) {
    this.#protocol = value;
    return this;
  }

  get hostname() {
    return this.#hostname;
  }

  set hostname(value) {
    this.#hostname = value;
    return this;
  }

  get port() {
    return this.#port;
  }

  set port(value) {
    this.#port = value;
    return this;
  }

  get path() {
    return this.#path;
  }

  set path(value) {
    this.#path = value;
    return this;
  }

  get query() {
    return this.#query;
  }

  set query(value) {
    this.#query = value;
    return this;
  }

  get fragment() {
    return this.#fragment;
  }

  set fragment(value) {
    this.#fragment = value;
    return this;
  }

  get userinfo() {
    return this.#userinfo;
  }

  set userinfo(value) {
    this.#userinfo = value;
    return this;
  }

  toString(options = {}) {
    if (this.#protocol === undefined)
      return "";

    let s = this.protocol + ":";

    // если стоит опция authority то обязательно выдаем это даже если пусто
    if (this.#hostname !== undefined || ("authority" in options && options["authority"])) {
      s += "//";

      // userinfo можно выключить
      if (this.#userinfo !== undefined && (!("port" in options) || options["port"])) s += this.#userinfo + "@";

      s += this.#hostname;

      // порт можно выключить
      if (this.#port !== undefined && (!("port" in options) || options["port"])) s += ":" + this.#port;
    }

    if (this.#path !== undefined && this.#path.length && (!("path" in options) || options["path"])) {
      s += this.#path;
    }

    if (this.#query !== undefined && this.#query.length && (!("query" in options) || options["query"])) {
      s += "?" + this.#query;
    }

    if (this.#fragment !== undefined && this.#fragment.length && (!("fragment" in options) || options["fragment"])) {
      s += "#" + this.#fragment;
    }

    return s;
  }
}

export { SomiAddress };
