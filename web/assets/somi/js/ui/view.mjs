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

class SomiUIViewStatus {
  static completed(value, locale, classes = "") {
    if (status == 1) return '<span class="' + classes + ' text-bg-success">' + locale.gettext("yes") + "</span>";

    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static onhold(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("yes") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("yes (auto)") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static commited(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("in progress") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-success">' + locale.gettext("fully") + "</span>";
      case 3:
        return '<span class="' + classes + ' text-bg-secondary">' + locale.gettext("partially") + "</span>";
      case 4:
        return '<span class="' + classes + ' text-danger">' + locale.gettext("failed") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static routed(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("in progress") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-success">' + locale.gettext("fully") + "</span>";
      case 3:
        return '<span class="' + classes + ' text-bg-secondary">' + locale.gettext("partially") + "</span>";
      case 4:
        return '<span class="' + classes + ' text-danger">' + locale.gettext("failed") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }
}

export { SomiUIViewStatus };
