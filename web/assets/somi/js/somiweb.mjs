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
import { SomiAuthUserInfo } from "./auth/userinfo.mjs";
import { SomiUrl } from "./url.mjs";

class SomiWebApplication extends SomiApplication {
  // экземпляр объекта содержащего данные OpenIDC UserInfo
  #userinfo;

  constructor() {
    const url = window.location.origin;
    super(SomiWebApplication.getCookie("SomiToken"), url);

    window.setInterval(() => {
      this.gc();
    }, 30 * 1000);
  }

  init() {
    super.init();
    this.#get_userinfo();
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

    return this.request(req);
  }

  // вызов контроллера по идентификатору и параметрам
  // возвращает обещание
  makeCall(id, params) {
    const widget_url = this.url.widget(id, params);

    let req = {
      method: "GET",
      url: widget_url,
    };

    return this.request(req);
  }

  // обещание загрузки JSON данных из assets
  getJSON(uri) {
    const json_url = this.url.asset(uri);

    let req = {
      method: "GET",
      url: json_url,
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          const json = JSON.parse(data);
          resolve(json);
        },
        (error) => {
          reject(error);
        },
      );
    });
  }

  // меняет язык и регион серверной сессии
  session_locale(code) {
    const url = this.url.call("somi.widgets.api.locale", { code: code });

    let req = {
      method: "PUT",
      url: url,
    };

    this.request(req).then(() => {
      window.location.reload();
    });
  }

  /// метод завершения текущей сессии пользователя приложения
  logout() {
    window.location.href = this.url.logout;
  }

  // вызывается когда обнаруживается что сессия потеряла авторизацию
  unauthorized() {
    this.logout();
  }

  get userinfo() {
    return this.#userinfo;
  }

  // запрос данных openidc userinfo
  #get_userinfo() {
    const url = this.url.auth_userinfo();

    let req = {
      method: "GET",
      url: url,
    };

    this.request(req).then(
      (data) => {
        this.#userinfo = new SomiAuthUserInfo(data);
      },
      (error) => {
        if (error.status === 401) {
          // userinfo должно быть доступно всегда
          // считаем что текущая сессия потеряла актуальность
          this.unauthorized();
        }
      },
    );
  }
}

var somi = new SomiWebApplication();

export { somi, SomiWebApplication };
