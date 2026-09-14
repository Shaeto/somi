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

/*
  JS класс центральной страницы сайта
*/

class SomiHomePage {
  #app;

  constructor(app) {
    this.#app = app;
  }

  /*
  смена текущего главного активного элемента на <id>
    widget_id     - уникальный идентификатор визуального элемента
    widget_params - объект с параметрами

    выходный uri имеет структуру : ?w=<widget id>&wp=<widget parameters>
*/
  goto(widget_id, widget_params) {
    window.location.href = this.#app.url.page(widget_id, widget_params);
  }
}

export { SomiHomePage };
