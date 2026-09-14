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

import { SomiApplication } from "./somi.mjs";
import { SomiHTTPrequest } from "./http.mjs";
import { SomiUrl } from "./url.mjs";

class SomiWebApplication extends SomiApplication {
  constructor() {
    var url = window.location.protocol + "//" + location.host.split(":")[0];
    super(SomiWebApplication.getCookie("SomiToken"), url);

    window.setInterval(() => { this.gc() }, 30 * 1000);
  }

  // утилита доступа до содержимого cookie заголовка запроса
  static getCookie(cookieName) {
    let cookies = document.cookie;
    let cookieArray = cookies.split("; ");

    for (let i = 0; i < cookieArray.length; i++) {
      let cookie = cookieArray[i];
      const index = cookie.indexOf("=");
      if (index < 0) {
        continue;
      }
      const name = cookie.slice(0, index);
      const value = cookie.slice(index + 1);
      if (name === cookieName) {
        return decodeURIComponent(value);
      }
    }
    return null;
  }

  // вызов генерации визуального элемента по идентификатору и параметрам
  // возвращает обещание
  renderWidget(id, params) {
    const widget_url = this.url.widget(id, params);

    let req = {
      method: "GET",
      url: widget_url,
    };

    return new SomiHTTPrequest().request(req);
  }

  // вызов контроллера по идентификатору и параметрам
  // возвращает обещание
  makeCall(id, params) {
    const widget_url = this.url.widget(id, params);

    let req = {
      method: "GET",
      url: widget_url,
    };

    return new SomiHTTPrequest().request(req);
  }

  // обещание выполнения произвольного запроса
  request(req) {
    return new SomiHTTPrequest().request(req);
  }

  // обещание загрузки JSON данных из assets
  getJSON(uri) {
    const json_url = this.url.asset(uri);

    let req = {
      method: "GET",
      url: json_url,
    };

    return new Promise((resolve, reject) => {
      new SomiHTTPrequest().request(req).then(
        (data) => {
          const json = JSON.parse(data);
          resolve(json);
        },
        (error) => { reject(error) }
      );
    });
  }

  // меняет язык и регион серверной сессии
  session_locale(code) {
    const url = this.url.call('somi.widgets.api.locale', { code: code });

    let req = {
      method: "PUT",
      url: url,
    };

    new SomiHTTPrequest().request(req).then(() => { window.location.reload(); });
  }

  /// метод завершения текущей сессии пользователя приложения
  logout() {
    window.location.href = this.url.logout;
  }
}

var somi = new SomiWebApplication();

export { somi, SomiWebApplication };
