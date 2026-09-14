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

import { SomiUrl } from "./url.mjs";
import { SomiHTTPrequest } from "./http.mjs";

class SomiLocale {
  #base_url;
  #code;
  // карта локализованных фраз доступных через метод i18n()
  #l10n;
  // карта локализации для библиотеки DataTable
  #datatable;

  constructor(base_url) {
    this.#base_url = base_url;
    this.#l10n = new Object();
    this.#datatable = new Object();
  }

  load(code) {
    this.code = code;
    this.l10n = {};
    this.datatable = {};

    if (this.language == "en")
      return new Promise((resolve, reject) => {
        resolve();
      });

    let promises = [];

    const json_url = new SomiUrl(this.#base_url).asset("somi/locale/" + this.language + ".json");

    let req1 = {
      method: "GET",
      url: json_url,
    };

    promises.push(
      new Promise((resolve, reject) => {
        new SomiHTTPrequest().request(req1).then(
          (data) => {
            const json = JSON.parse(data);
            this.l10n = json;
            resolve();
          },
          (error) => {
            resolve();
          },
        );
      }),
    );

    const dt_json_url = new SomiUrl(this.#base_url).asset("datatables/" + this.language + ".json");

    let req2 = {
      method: "GET",
      url: dt_json_url,
    };

    promises.push(
      new Promise((resolve, reject) => {
        new SomiHTTPrequest().request(req2).then(
          (data) => {
            const json = JSON.parse(data);
            this.datatable = json;
            resolve();
          },
          (error) => {
            resolve();
          },
        );
      }),
    );

    return Promise.all(promises);
  }

  get code() {
    if (this.#code === undefined) return "en_EN";

    return this.#code;
  }

  set code(value) {
    if (value == "ru_RU") {
      if (this.#code != value) {
        this.l10n = {};
        this.datatable = {};
      }
      this.#code = value;
    } else if (value == "en_EN") {
      if (this.#code != value) {
        this.l10n = {};
        this.datatable = {};
      }
      this.#code = value;
    }
  }

  get language() {
    if (this.code == "ru_RU") {
      return "ru";
    } else if (this.code == "en_EN") {
      return "en";
    }
  }

  get l10n() {
    return this.#l10n;
  }

  set l10n(obj) {
    // внимание, копирование вместо перемещение делается для поддержания
    // истинности оригинальной ссылки на карту
    for (var member in this.#l10n) delete this.#l10n[member];
    for (const [key, value] of Object.entries(obj)) {
      this.#l10n[key] = value;
    }
  }

  get datatable() {
    return this.#datatable;
  }

  set datatable(obj) {
    // внимание, копирование вместо перемещение делается для поддержания
    // истинности оригинальной ссылки на карту
    for (var member in this.#datatable) delete this.#datatable[member];
    for (const [key, value] of Object.entries(obj)) {
      this.#datatable[key] = value;
    }
  }

  // возвращает строку перевода, если строка содержится в таблице перевода, или исходный текст если нет
  gettext(text) {
    if (this.#l10n !== undefined && "i18n" in this.#l10n) {
      if (text in this.#l10n.i18n) {
        const t = this.#l10n.i18n[text];
        if (t.length === 0)
          return text;
        if (!Array.isArray(t)) return t;
        return t[0];
      }
    }
    return text;
  }

  // для сообщений во множественном числе
  ngettext(s_text, p_text, n) {
    if (n === 1)
      return this.gettext(s_text);

    if (this.#l10n !== undefined && "i18n" in this.#l10n) {
      if (p_text in this.#l10n.i18n) {
        const t = this.#l10n.i18n[p_text];
        if (t.length === 0)
          return p_text;
        if (!Array.isArray(t)) return t;
        // TODO: добавить поддержку множественных форм, пока вычисление происходит верно только для русского и английских языков
        let plural = 0;
        if (n === undefined) n = 1;
        if (this.language === "ru") {
          plural =
            n % 10 == 1 && n % 100 != 11 ? 0 : n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 10 || n % 100 >= 20) ? 1 : 2;
        } else {
          plural = n > 1 ? 1 : 2;
        }
        if (plural >= t.length || t[plural] === undefined) return t[0];
        return t[plural];
      }
    }
    return p_text;
  }
}

export { SomiLocale };
